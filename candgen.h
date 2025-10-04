#pragma once

#include <map>
#include <queue>

#include "ska/bytell_hash_map.hpp"
#include "statistics.h"
#include "similarity.h"

struct CandidateGenOrigOrderPolicy {
  template <class Algorithm>
  struct CandidateGenerator {
    enum { BRUTEFORCE = false };

    using Skyband = typename Algorithm::Skyband;
    using AlgoRecord = typename Algorithm::AlgoRecord;
    using RecordQueue = typename Algorithm::RecordQueue;
    using Candidates = typename Algorithm::Candidates;
    using PosFilterPolicy = typename Algorithm::PosFilterPolicy;

    // Index (3)
    struct IndexItem {
      unsigned int setid;
      typename PosFilterPolicy::InvIndexField posfilterfield;
      IndexItem(const unsigned int setid) : setid(setid) {}
    };

    using IndexList = std::deque<IndexItem>;
    using Index = ska::bytell_hash_map<token_type, IndexList>;

    Index index;

    CandidateGenerator() {
      // index.set_deleted_key(INT_MAX-1);
    }

    void inline removefromindex(unsigned int token, unsigned int /* recpos */, unsigned long removeditems,
                                _Statistics &statistics) {
      typename Index::iterator ilit = index.find(token);
      IndexList &il = ilit->second;

      // Make sure we remove the correct element
      assert(!il.empty());
      assert(il.front().setid == removeditems);

      // remove set from index list
      il.pop_front();

      if (il.empty()) {
        statistics.invlistdelete.inc();
        index.erase(ilit);
      }
    }

    void inline generate(Skyband &skyband, RecordQueue &records, unsigned int removeditems, AlgoRecord &record,
                         unsigned int recordid, _Statistics &statistics, Candidates &candidates) {
      for (unsigned int recpos = 0; recpos < record.tokens.size(); ++recpos) {
        statistics.lookups.inc();
        unsigned int token = record.tokens[recpos];

        // Compute upper bound for similarity based on probing position
        double probing_upper_bound = Jaccard::upperbound_probe(record.tokens.size(), recpos);

        // get insert list (created here if it does not exist)
        IndexList &indexlist = index[token];
        typename IndexList::reverse_iterator ilit = indexlist.rbegin();
        for (; ilit != indexlist.rend(); ++ilit) {
          statistics.preCandidates.inc();
          AlgoRecord &indexrecord = records[ilit->setid - removeditems];

          // Get threshold

          // First, get endtime of potential candidate
          double endtime = std::min(indexrecord.endtime, record.endtime);

          // Get similarity lower bound from top-k index (c)
          if (indexrecord.candidateCount == 0) {
            indexrecord.canddata.threshold = skyband.threshold(endtime);
          }

          if (probing_upper_bound < indexrecord.canddata.threshold) {
            // Probing further preCandidates from this index list is hopeless, they
            // cannot reach the required threshold to be in the top-k index
            break;
          }

          // Add to candidate set if required
          if (indexrecord.candidateCount == 0) {
            candidates.push_back(ilit->setid);
          }
          // Increase candidate count
          indexrecord.candidateCount += 1;

          // Move data from index to candidate data
          PosFilterPolicy::copyIndex2Candidate(ilit->posfilterfield, indexrecord.posfilterfield);

          // Save probing position
          PosFilterPolicy::saveprobepos(indexrecord.posfilterfield, recpos);
        }

        // indexing: we already have the list, so let's add the current set
        // See definition of removeditems for more information about the ID
        // we put in the index
        indexlist.push_back(IndexItem(recordid));
        PosFilterPolicy::fillinvindexfield(indexlist.back().posfilterfield, recpos);
      }
    }
  };
};

struct CandidateGenOptOrderPolicy {
  template <class Algorithm>
  struct CandidateGenerator {
    enum { BRUTEFORCE = false };
    using Skyband = typename Algorithm::Skyband;
    using AlgoRecord = typename Algorithm::AlgoRecord;
    using RecordQueue = typename Algorithm::RecordQueue;
    using Candidates = typename Algorithm::Candidates;
    using PosFilterPolicy = typename Algorithm::PosFilterPolicy;

    // Index (3)
    struct IndexItem {
      unsigned int setid;
      typename PosFilterPolicy::InvIndexField posfilterfield;
      IndexItem(const unsigned int setid) : setid(setid) {}
    };

    using IndexList = std::deque<IndexItem>;
    using Index = std::map<token_type, IndexList>;

    Index index;

    CandidateGenerator() {
      // index.set_deleted_key(INT_MAX-1);
    }

    void inline removefromindex(unsigned int token, unsigned int /* recpos */, unsigned long removeditems,
                                _Statistics &statistics) {
      typename Index::iterator ilit = index.find(token);
      IndexList &il = ilit->second;

      // Make sure we remove the correct element
      assert(!il.empty());
      assert(il.front().setid == removeditems);

      // remove set from index list
      il.pop_front();

      if (il.empty()) {
        statistics.invlistdelete.inc();
        index.erase(ilit);
      }
    }

    using prio_element_type = std::pair<token_type, unsigned int>;
    struct cmp_indexlist {
      bool operator()(const prio_element_type &i1, const prio_element_type &i2) const {
        // priority queue order by index list length
        return i1.second > i2.second;
      }
    };

    using IndexListHeap = std::priority_queue<prio_element_type, std::vector<prio_element_type>, cmp_indexlist>;

    void inline generate(Skyband &skyband, RecordQueue &records, unsigned int removeditems, AlgoRecord &record,
                         unsigned int recordid, _Statistics &statistics, Candidates &candidates) {
      // First, ensure that there is an index list for all tokens
      IndexListHeap heap;
      for (unsigned int recpos = 0; recpos < record.tokens.size(); ++recpos) {
        unsigned int token = record.tokens[recpos];
        IndexList &il = index[token];
        heap.emplace(token, il.size());
      }

      unsigned int recpos = 0;
      while (!heap.empty()) {
        statistics.lookups.inc();

        // Compute upper bound for similarity based on probing position
        double probing_upper_bound = Jaccard::upperbound_probe(record.tokens.size(), recpos);

        // get insert list, if it does not exist, create before
        IndexList &indexlist = index[heap.top().first];
        heap.pop();
        typename IndexList::reverse_iterator ilit = indexlist.rbegin();
        for (; ilit != indexlist.rend(); ++ilit) {
          statistics.preCandidates.inc();
          AlgoRecord &indexrecord = records[ilit->setid - removeditems];

          // Get threshold

          // First, get endtime of potential candidate
          double endtime = std::min(indexrecord.endtime, record.endtime);

          // Get similarity lower bound from top-k index (c)
          if (indexrecord.candidateCount == 0) {
            indexrecord.canddata.threshold = skyband.threshold(endtime);
          }

          if (probing_upper_bound <= indexrecord.canddata.threshold) {
            // Probing further preCandidates from this index list is hopeless, they
            // cannot reach the required threshold to be in the top-k index
            break;
          }

          // Add to candidate set if required
          if (indexrecord.candidateCount == 0) {
            candidates.push_back(ilit->setid);
          }
          // Increase candidate count
          indexrecord.candidateCount += 1;

          // Move data from index to candidate data
          PosFilterPolicy::copyIndex2Candidate(ilit->posfilterfield, indexrecord.posfilterfield);

          // Save probing position
          PosFilterPolicy::saveprobepos(indexrecord.posfilterfield, recpos);
        }

        // indexing: we already have the list, so let's add the current set
        // See definition of removeditems for more information about the ID
        // we put in the index
        indexlist.emplace_back(recordid);
        PosFilterPolicy::fillinvindexfield(indexlist.back().posfilterfield, recpos);
        ++recpos;
      }
    }
  };
};

struct CandidateGenBruteForcePolicy {
  template <class Algorithm>
  struct CandidateGenerator {
    enum { BRUTEFORCE = true };

    using Skyband = typename Algorithm::Skyband;
    using AlgoRecord = typename Algorithm::AlgoRecord;
    using RecordQueue = typename Algorithm::RecordQueue;
    using Candidates = typename Algorithm::Candidates;
    using PosFilterPolicy = typename Algorithm::PosFilterPolicy;

    void inline removefromindex(unsigned int /* token */, unsigned int /*recpos */, unsigned long /*removeditems */,
                                _Statistics & /*statistics*/) {}

    void inline generate(const Skyband & /* skyband */, RecordQueue &records, unsigned int removeditems,
                         AlgoRecord & /* record */, unsigned int recordid, _Statistics &statistics,
                         Candidates &candidates) {
      for (unsigned int indrecid = removeditems; indrecid < recordid; ++indrecid) {
        statistics.preCandidates.inc();

        AlgoRecord &indexrecord = records[indrecid - removeditems];

        // Add to candidate set if required
        candidates.push_back(indrecid);
        // Increase candidate count
        indexrecord.candidateCount += 1;
      }
    }
  };
};
