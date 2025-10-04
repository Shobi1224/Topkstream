#pragma once

#include <boost/multi_index/composite_key.hpp>
#include <boost/multi_index/identity.hpp>
#include <boost/multi_index/member.hpp>
#include <boost/multi_index/ordered_index.hpp>
#include <boost/multi_index/ranked_index.hpp>
#include <boost/multi_index_container.hpp>
#include <climits>
#include <deque>

#include "algorithm.h"
#include "batch_no_batch.h"
#include "candgen.h"
#include "output.h"
#include "similarity.h"
#include "skyband.h"
#include "timeoutput.h"
#include "timing.h"
#include "verify.h"

template <class SimilarityPolicy, class _PosFilterPolicy, class InsertPolicy = nobatchinsert,
          class CandGenOrderPolicy = CandidateGenOrigOrderPolicy, class SkybandPolicy = OptSkyband>
class TopKStream final : public Algorithm {
 public:
  using Skyband = typename SkybandPolicy::SkyBand;

 private:
  Skyband skyband;
  using Interval = typename Skyband::Interval;

 public:
  typedef Jaccard Similarity;
  struct CandData {
    Similarity::threshold_type threshold;
  };

  class AlgoRecord final : public Record {
   public:
    AlgoRecord(Record &&record) : Record{std::move(record)} {}
    unsigned int candidateCount{0};
    CandData canddata;
    typename _PosFilterPolicy::CandidatesField posfilterfield;
  };
  typedef std::deque<AlgoRecord> RecordQueue;

 private:
  /* removeditems counts how many sets were already removed.
   * This is useful for the index: We store there the positions of the records
   * as if records were never removed. In order to get the correct
   * record, we subtract removeditems from the value the index returns. This
   * also requires that we add the value of removeditems to the IDs we add to
   * the index.
   */

  unsigned long removeditems{0};
  unsigned long next_recordid{0};
  report_topk &skyband_reporter;

 protected:
  // Records (1)
  RecordQueue records;
  RecordQueue foreigngrecords;

  using self = TopKStream<SimilarityPolicy, _PosFilterPolicy, InsertPolicy, CandGenOrderPolicy, SkybandPolicy>;

  friend ContJoin<self>;
  ContJoin<self> _contjoin;

 public:
  // Candidates (4)
  //
 public:
  typedef _PosFilterPolicy PosFilterPolicy;
  typedef std::vector<unsigned int> Candidates;

  typedef typename CandGenOrderPolicy::template CandidateGenerator<self> CandidateGenerator;
  CandidateGenerator candgen;

  // Constructor
  TopKStream(unsigned int k, double windowsize, report_topk &skyband_reporter, const std::string &settimefile = "")
      : Algorithm(k, windowsize, settimefile), skyband(k, statistics), skyband_reporter(skyband_reporter) {}

  // addrecord and addforeignrecord must use swap to get the integer vector from record,
  // such that record refers to an empty record after the respective calls
  void addrecord(Record &&record) override;

 private:
  void handlerecord(unsigned int recordid, AlgoRecord &record);

 public:
  void contjoin() override;
  // static void printjoinpairs(JoinPairs & jp, unsigned int count=INT_MAX);
  // bool verify(JoinPairs & jp);
  virtual void phaseout(double anchortime);
  virtual ~TopKStream() {}
};

template <class SimilarityPolicy, class PosFilterPolicy, class InsertPolicy, class CandGenOrderPolicy,
          class SkybandPolicy>
void TopKStream<SimilarityPolicy, PosFilterPolicy, InsertPolicy, CandGenOrderPolicy, SkybandPolicy>::addrecord(
    Record &&record) {
  records.emplace_back(std::move(record));
}

template <class SimilarityPolicy, class PosFilterPolicy, class InsertPolicy, class CandGenOrderPolicy,
          class SkybandPolicy>
void TopKStream<SimilarityPolicy, PosFilterPolicy, InsertPolicy, CandGenOrderPolicy, SkybandPolicy>::phaseout(
    double anchortime) {
  skyband.purge(anchortime);
  while (!records.empty() && records.front().endtime <= anchortime) {
    // get record
    AlgoRecord &record = records.front();
    // First, remove from index
    unsigned int recpos = 0;
    auto tokit = record.tokens.begin();
    for (; tokit != record.tokens.end(); ++tokit, ++recpos) {
      candgen.removefromindex(*tokit, recpos, removeditems, statistics);
    }

    // Third, remove from record list
    records.pop_front();

    ++removeditems;
  }
}

template <class SimilarityPolicy, class PosFilterPolicy, class InsertPolicy, class CandGenOrderPolicy,
          class SkybandPolicy>
void TopKStream<SimilarityPolicy, PosFilterPolicy, InsertPolicy, CandGenOrderPolicy, SkybandPolicy>::contjoin() {
  _contjoin(*this, records, removeditems, next_recordid);
}

template <class SimilarityPolicy, class PosFilterPolicy, class InsertPolicy, class CandGenOrderPolicy,
          class SkybandPolicy>
void TopKStream<SimilarityPolicy, PosFilterPolicy, InsertPolicy, CandGenOrderPolicy, SkybandPolicy>::handlerecord(
    unsigned int recordid, AlgoRecord &record) {
  persettimingstart();
  record.endtime = record.starttime + windowsize;
  currenttime = record.starttime;

  // Remove old elements
  phaseout(currenttime);

  Candidates candidates;

  candgen.generate(skyband, records, removeditems, record, recordid, statistics, candidates);

  typedef typename InsertPolicy::template inserter<Skyband> Inserter;
  Inserter inserter;

  for (auto &cand : candidates) {
    statistics.candidates.inc();
    AlgoRecord &indexrecord = records[cand - removeditems];
    double endtime = std::min(indexrecord.endtime, record.endtime);

    // take threshold, compute minimum overlap (only needed for PosFilterPolicy)
    unsigned int minoverlap =
        Similarity::minoverlap(record.tokens.size(), indexrecord.tokens.size(), indexrecord.canddata.threshold);
    unsigned int overlap = PosFilterPolicy::computeoverlap(record.tokens, indexrecord.tokens, minoverlap,
                                                           indexrecord.posfilterfield, indexrecord.candidateCount);
    assert(indexrecord.candidateCount != 0);
    // We no longer need candidateCount, so let's reset it
    indexrecord.candidateCount = 0;

    assert(CandidateGenerator::BRUTEFORCE || minoverlap != 1 || overlap != 0);
    // computeoverlap returns 0 if real overlap is smaller than minoverlap
    if (overlap == 0) {
      continue;
    }

    double similarity = Similarity::computesim(record.tokens.size(), indexrecord.tokens.size(), overlap);
    double threshold = skyband.threshold(endtime);
    if (similarity <= threshold) {
      continue;
    }

    inserter.insertinterval(skyband, Interval(recordid, cand, endtime, similarity));
  }
  inserter.finishbatch(skyband);

  skyband.report_topk(skyband_reporter, recordid);

  statistics.windowsize.record(recordid - removeditems);
  persettimingstop();
}
