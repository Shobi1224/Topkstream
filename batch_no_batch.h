#ifndef TOPKSTREAM_BATCH_NO_BATCH_H
#define TOPKSTREAM_BATCH_NO_BATCH_H

struct nobatchinsert {
  template <class Skyband>
  struct inserter {
    using Interval = typename Skyband::Interval;
    inline void insertinterval(Skyband& skyband, const Interval& interval) {
      std::array<std::reference_wrapper<const Interval>, 1> candidates = {interval};
      skyband.update(candidates);
    }
    // Nothing to do, already inserted
    inline void finishbatch(Skyband& /*skyband*/) {}
  };
};

struct batchinsert {
  template <class Skyband>
  struct inserter {
    using Interval = typename Skyband::Interval;
    typedef std::vector<Interval> Batch;
    Batch batch;

    // Store in batch
    inline void insertinterval(Skyband& /*skyband*/, const Interval& interval) { batch.push_back(interval); }

    // Now insert elements from batch (as far as still required)
    void finishbatch(Skyband& skyband) {
      skyband.update(batch);
      batch.clear();
    }
  };
};

#endif
