#pragma once

#include <algorithm>
#include <boost/container_hash/hash.hpp>
#include <cassert>
#include <climits>
#include <deque>
#include <queue>
#include <set>

#include "ska/bytell_hash_map.hpp"

#include "algorithm.h"
#include "similarity.h"
#include "skyband.h"
#include "verify.h"

class TopKStreamStatic final : public Algorithm {
 public:
  class AlgoRecord final : public Record {
   public:
     AlgoRecord(Record && record) : Record{std::move(record)} {}
    unsigned int candidateCount{0};
    long recordid;
  };
  typedef std::deque<AlgoRecord> RecordQueue;

 private:
  typedef Jaccard Similarity;

  /* removeditems counts how many sets were already removed.
   * This is useful for the index: We store there the positions of the records
   * as if records were never removed. In order to get the correct
   * record, we subtract removeditems from the value the index returns. This
   * also requires that we add the value of removeditems to the IDs we add to
   * the index.
   */

  unsigned long removeditems{0};
  unsigned long next_recordid{0};

  report_topk& topk_reporter;

  const unsigned long batchsize{1};
  unsigned long curbatchsize{0};

  using RecordPointers = std::vector<AlgoRecord*>;
  RecordPointers recordpointers;

 protected:
  // Records (1)
  RecordQueue records;
  RecordQueue foreigngrecords;

  // Interval (2)
  struct Interval {
    const int set1id;
    const int set2id;
    const double similarity;
    Interval(const unsigned int set1id, const unsigned int set2id, const double similarity)
        : set1id(set1id), set2id(set2id), similarity(similarity) {}
    bool operator<(const Interval& i2) const {
      if (similarity != i2.similarity) {
        return similarity > i2.similarity;
      } else if (set1id != i2.set1id) {
        return set1id < i2.set1id;
      }
      return set2id < i2.set2id;
    }
  };

  struct records_by_size {
    bool operator()(const AlgoRecord* p1, const AlgoRecord* p2) const {
      if (p1->tokens.size() != p2->tokens.size()) {
        return p1->tokens.size() < p2->tokens.size();
      }
      return p1->recordid < p2->recordid;
    }
  };

  using ResultMap = std::set<Interval>;
  ResultMap curresult;

  using self = TopKStreamStatic;

  friend ContJoin<self>;
  ContJoin<self> _contjoin;

  // Inverted list index
  struct InvList_ListItem {
    unsigned int recordid;
    unsigned int position;
    InvList_ListItem(unsigned int recordid, unsigned int position) : recordid(recordid), position(position) {}
    InvList_ListItem() { assert(0); /* should never be called, required by resize */ }
  };
  using InvListContainer = std::vector<InvList_ListItem>;
  struct InvListItem {
    InvListContainer list;
  };
  //
  using InvList = ska::bytell_hash_map<unsigned int, InvListItem>;

  // duplicate avoidance
  struct DedupItem {
    const unsigned int recid1;
    const unsigned int recid2;
    DedupItem(const unsigned int recid1, const unsigned int recid2)
        : recid1(recid1 < recid2 ? recid1 : recid2), recid2(recid1 < recid2 ? recid2 : recid1) {}
    bool operator==(const DedupItem& d2) const { return recid1 == d2.recid1 && recid2 == d2.recid2; }
  };
  struct DedupItemHash {
    size_t operator()(const DedupItem& item) const {
      return boost::hash<std::pair<unsigned int, unsigned int>>()(std::make_pair(item.recid1, item.recid2));
    }
  };
  using DedupKeeper = ska::bytell_hash_set<DedupItem, DedupItemHash>;

  // event queue

  struct static_event {
    unsigned int recordidbegin;
    unsigned int recordidend;
    unsigned int position;
    unsigned int reclen;
    double threshold;
    static_event(unsigned int recordidbegin, unsigned int recordidend, unsigned int position, unsigned int reclen,
                 double threshold)
        : recordidbegin(recordidbegin),
          recordidend(recordidend),
          position(position),
          reclen(reclen),
          threshold(threshold) {}
    bool operator<(const static_event& e2) const {
      if (threshold != e2.threshold) {
        return threshold < e2.threshold;
      } else {
        return reclen > e2.reclen;
      }
    }
  };
  using EventHeap = std::priority_queue<static_event, std::vector<static_event>>;

 public:
  // Constructor
  TopKStreamStatic(unsigned int k, double windowsize, report_topk& topk_reporter, const std::string& settimefile = "")
      : Algorithm(k, windowsize, settimefile), topk_reporter(topk_reporter) {}

  TopKStreamStatic(unsigned int k, double windowsize, report_topk& topk_reporter, const unsigned int batchsize)
      : Algorithm(k, windowsize, ""), topk_reporter(topk_reporter), batchsize(batchsize) {}

  void addrecord(Record&& record) override;

 protected:
  void handlerecord(unsigned int recordid, AlgoRecord& record);
  void purge(double currenttime);

 public:
  void contjoin() override;
  void printrelevant();
  void report_topk_items(unsigned int recordid);
  void computejoin(unsigned int recordid);
  ~TopKStreamStatic() {}
};

void TopKStreamStatic::addrecord(Record&& record) {
  records.emplace_back(std::move(record));
  records.back().recordid = records.size() + removeditems - 1;
}


void TopKStreamStatic::purge(double currenttime) {
  // Remove from record list
  size_t remove_count = 0;
  bool recordpointers_from_scratch = false;

  auto recit = records.begin();
  while (recit != records.end() && recit->endtime <= currenttime) {
    remove_count++;
    ++recit;
  }
  if (std::log(records.size()) < remove_count) {
    recordpointers_from_scratch = true;
    recordpointers.clear();
  }

  while (!records.empty() && records.front().endtime <= currenttime) {
    if (!recordpointers_from_scratch) {
      auto pnt_it = std::lower_bound(recordpointers.begin(), recordpointers.end(), &records.front(), records_by_size());
      if (pnt_it != recordpointers.end() && (*pnt_it)->recordid == records.front().recordid) {
        recordpointers.erase(pnt_it);
      } else {
        assert(false);
      }
    }
    records.pop_front();
    ++removeditems;
  }
}

void TopKStreamStatic::contjoin() { _contjoin(*this, records, removeditems, next_recordid); }

// Algorithm 4 from Paper

void TopKStreamStatic::handlerecord(unsigned int recordid, AlgoRecord& record) {
  curbatchsize += 1;

  record.endtime = record.starttime + windowsize;
  currenttime = record.starttime;

  if (curbatchsize >= batchsize) {
    persettimingstart();

    purge(currenttime);

    if (recordpointers.empty()) {
      // Insert recordpointers
      std::for_each(records.begin(), records.begin() + (recordid - removeditems + 1), [this](auto& item) {
        if (!item.tokens.empty()) {
          recordpointers.push_back(&item);
        }
      });
      if (recordpointers.empty()) {
        return;
      }
      // sort recordpointers by size
      std::sort(recordpointers.begin(), recordpointers.end(), records_by_size());

    } else {
      auto endit = records.begin() + (recordid - removeditems + 1);
      for (auto recit = endit - curbatchsize; recit != endit; ++recit) {
        auto insert_it = std::lower_bound(recordpointers.begin(), recordpointers.end(), &*recit, records_by_size());
        recordpointers.insert(insert_it, &*recit);
      }
    }
    computejoin(recordid);

    persettimingstop();

    report_topk_items(recordid);

    curbatchsize = 0;
  }
};

void TopKStreamStatic::computejoin(unsigned int /*recordid*/) {
  curresult.clear();
  InvList invlist;

  EventHeap eventqueue;
  DedupKeeper dedupkeeper;
  // Schedule events for each length class position
  unsigned int curlen = recordpointers.front()->tokens.size();
  unsigned int lenrangebegin = 0;
  for (auto it = recordpointers.begin();; ++it) {
    if (it == recordpointers.end() || (*it)->tokens.size() != curlen) {
      // if at end of lenrange or past last record
      unsigned int lenrangeend = it - recordpointers.begin();
      eventqueue.emplace(lenrangebegin, lenrangeend, 0, curlen, Similarity::upperbound_probe(curlen, 0));
      if (it != recordpointers.end()) {
        curlen = (*it)->tokens.size();
        lenrangebegin = lenrangeend;
      } else {
        break;
      }
    }
  }
  bool do_index_insertion = true;
  Similarity::threshold_type thres = 0;
  while (eventqueue.size() > 0) {
    static_event curevent = eventqueue.top();
    eventqueue.pop();
    auto reclen = curevent.reclen;
    if (curresult.size() == k && curresult.rbegin()->similarity >= curevent.threshold) {
      break;
    }
    for (unsigned int s_recordid = curevent.recordidbegin; s_recordid < curevent.recordidend; ++s_recordid) {
      auto& record = *recordpointers[s_recordid];
      auto token = record.tokens[curevent.position];

      auto& invlistitem = invlist[token];

      statistics.lookups.inc();

      for (auto it = invlistitem.list.begin(); it != invlistitem.list.end(); ++it) {
        auto indrecid = it->recordid;
        auto& indexedrecord = *recordpointers[indrecid];
        auto indreclen = indexedrecord.tokens.size();
        auto indpos = it->position;

        // list shortening - SimilarityUpperBound-Access
        if (Similarity::upperbound_access(reclen, indreclen, curevent.position, indpos) < thres) {
          invlistitem.list.resize(invlistitem.list.end() - it);
          break;
        }

        statistics.preCandidates.inc();

        // length filter
        if (indreclen >= Similarity::minsize(indreclen, thres) &&
            indreclen <= Similarity::maxsize_orig(indreclen, thres)) {
          DedupItem testpair(s_recordid, indrecid);
          if (dedupkeeper.find(testpair) == dedupkeeper.end()) {
            // candcount += 1
            statistics.candidates.inc();
            auto maxrecprobepos = Similarity::maxprefix(reclen, thres);
            auto maxindrecprobepos = Similarity::maxprefix(indreclen, thres);

            auto minoverlap = Similarity::minoverlap(reclen, indreclen, thres);
            auto overlap =
                overlappair_pos(record.tokens, indexedrecord.tokens, minoverlap, curevent.position + 1, indpos + 1, 1);
            auto sim_val = Similarity::computesim(reclen, indreclen, overlap.overlap);

            if (overlap.overlap != 0 && overlap.nextmatch1 < maxrecprobepos && overlap.nextmatch2 < maxindrecprobepos) {
              dedupkeeper.emplace(s_recordid, indrecid);
            }

            curresult.emplace(recordpointers[s_recordid]->recordid, recordpointers[indrecid]->recordid, sim_val);
            if (curresult.size() > k) {
              curresult.erase(std::prev(curresult.end()));
            }
            if (curresult.size() == k) {
              thres = curresult.rbegin()->similarity;
            }
          }
        }
      }

      if (do_index_insertion) {
        auto upper_bound_index = Similarity::upperbound_index(reclen, curevent.position);
        if (upper_bound_index > thres) {
          invlist[token].list.push_back(InvList_ListItem(s_recordid, curevent.position));
        } else {
          do_index_insertion = false;
        }
      }
    }

    //
    if (curevent.position + 1 < reclen) {
      // SimilarityUpperBound-Probe
      auto upper_bound = Similarity::upperbound_probe(reclen, curevent.position + 1);
      eventqueue.emplace(curevent.recordidbegin, curevent.recordidend, curevent.position + 1, reclen, upper_bound);
    }
  }
}

void TopKStreamStatic::printrelevant() {}

void TopKStreamStatic::report_topk_items(unsigned int recordid) { topk_reporter.report(curresult, k, recordid); }
