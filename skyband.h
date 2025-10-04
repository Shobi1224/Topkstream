#ifndef TOPKSTREAM_SKYBAND_H
#define TOPKSTREAM_SKYBAND_H

#include <boost/multi_index/composite_key.hpp>
#include <boost/multi_index/identity.hpp>
#include <boost/multi_index/member.hpp>
#include <boost/multi_index/ordered_index.hpp>
#include <boost/multi_index/ranked_index.hpp>
#include <boost/multi_index_container.hpp>
#include <queue>
#include <set>

#include "output.h"
#include "statistics.h"

struct NaiveSkyband {
  struct SkyBand {
    struct Interval {
      int set1id;
      int set2id;
      double endtime;
      double similarity;
      Interval(unsigned int set1id, unsigned int set2id, double endtime, double similarity)
          : set1id(set1id), set2id(set2id), endtime(endtime), similarity(similarity) {}
      bool operator<(const Interval &i2) const {
        if (similarity != i2.similarity) {
          return similarity > i2.similarity;
        } else if (endtime != i2.endtime) {
          return endtime > i2.endtime;
        } else if (set1id != i2.set1id) {
          return set1id < i2.set1id;
        }
        return set2id < i2.set2id;
      }
    };

    // Join Pairs (2)
    typedef std::set<Interval> JoinPairs;

    JoinPairs joinpairs;

    unsigned int k;
    _Statistics &statistics;

    SkyBand(unsigned int k, _Statistics &statistics) : k(k), statistics(statistics) {}

    template <class C>
    void update(C &candidates) {
      statistics.stockadd.add(candidates.size());
      joinpairs.insert(candidates.begin(), candidates.end());
      statistics.stocksize.record(joinpairs.size());
    }

    inline double threshold(double /* endtime */) { return 0; }

    void purge(double currenttime) {
      auto it = joinpairs.begin();
      while (it != joinpairs.end()) {
        if (it->endtime <= currenttime) {
          joinpairs.erase(it++);
        } else {
          it++;
        }
      }
    }

    void printjoinpairs(unsigned int count) {
      auto jpit = joinpairs.begin();
      unsigned int i = 0;
      for (; jpit != joinpairs.end() && i != count; ++jpit) {
        std::cout << i << ": (" << jpit->set1id << ", " << jpit->set2id << ", " << jpit->endtime << ", "
                  << jpit->similarity << ")" << std::endl;
        ++i;
      }
    }

    void report_topk(report_topk &skyband_reporter, const int current_window) const {
      skyband_reporter.report(joinpairs, k, current_window);
    }
  };
};

struct GenSkyband {
  struct SkyBand {
    struct staircaseitem {
      double similarity;
      double endtime;
      bool operator<(const staircaseitem &i2) const { return endtime < i2.endtime; }
      // Constructor
      staircaseitem(double similarity, double endtime) : similarity(similarity), endtime(endtime) {}
    };
    typedef std::set<staircaseitem> Staircase;
    Staircase kstaircase;

    struct Interval {
      int set1id;
      int set2id;
      double endtime;
      double similarity;
      Interval(unsigned int set1id, unsigned int set2id, double endtime, double similarity)
          : set1id(set1id), set2id(set2id), endtime(endtime), similarity(similarity) {}
      bool operator<(const Interval &i2) const {
        if (similarity != i2.similarity) {
          return similarity > i2.similarity;
        } else if (endtime != i2.endtime) {
          return endtime > i2.endtime;
        } else if (set1id != i2.set1id) {
          return set1id < i2.set1id;
        }
        return set2id < i2.set2id;
      }
    };

    struct Interval_endtime_order {
      bool operator()(const Interval &i1, const Interval &i2) const {
        if (i1.endtime != i2.endtime) {
          return i1.endtime < i2.endtime;
        } else if (i1.set2id != i2.set2id) {
          return i1.set2id < i2.set2id;
        }
        return i1.set1id < i2.set1id;
      }
    };

    struct Rev_Interval_endtime_order {
      bool operator()(const Interval &i1, const Interval &i2) const { return Interval_endtime_order()(i2, i1); }
    };

    typedef std::set<Interval, Interval_endtime_order> IntervalsByEndtime;

    IntervalsByEndtime skybandbyendtime;

    // Join Pairs (2)
    typedef std::set<Interval> JoinPairs;

    JoinPairs skyband;

    unsigned int k;
    _Statistics &statistics;

    SkyBand(unsigned int k, _Statistics &statistics) : k(k), statistics(statistics) {}

    template <class C>
    void update(C &candidates) {
      statistics.stockadd.add(candidates.size());
      typedef std::priority_queue<Interval, std::vector<Interval>, Rev_Interval_endtime_order> H;
      H h;
      JoinPairs candidates2;
      candidates2.swap(skyband);
      candidates2.insert(candidates.begin(), candidates.end());
      skyband.clear();
      skybandbyendtime.clear();
      kstaircase.clear();
      for (auto &cand : candidates2) {
        if (h.size() < k) {
          assert(skyband.size() == skybandbyendtime.size());
          skyband.insert(cand);
          skybandbyendtime.insert(cand);
          assert(skyband.size() == skybandbyendtime.size());
          h.push(cand);
          if (h.size() == k) {
            kstaircase.insert(staircaseitem(cand.similarity, h.top().endtime));
          }
        } else {
          if (cand.endtime <= h.top().endtime) {
            continue;
          } else {
            skyband.insert(cand);
            skybandbyendtime.insert(cand);
            assert(skyband.size() == skybandbyendtime.size());
            h.push(cand);
            h.pop();
            kstaircase.insert(staircaseitem(cand.similarity, h.top().endtime));
          }
        }
      }
      statistics.stocksize.record(skyband.size());
    }

    double threshold(double endtime) {
      auto sit = kstaircase.lower_bound(staircaseitem(0, endtime));
      if (sit != kstaircase.end()) {
        return sit->similarity;
      } else {
        return 0;
      }
    }

    void purge(double currenttime) {
      // Second, remove from skyband
      IntervalsByEndtime::iterator skit2, skit = skybandbyendtime.begin();
      while (skit != skybandbyendtime.end() && skit->endtime <= currenttime) {
        skit2 = skit;
        ++skit;
        skyband.erase(*skit2);
        skybandbyendtime.erase(skit2);
        assert(skyband.size() == skybandbyendtime.size());
      }

      // Remove from staircase
      Staircase::iterator sit2, sit = kstaircase.begin();
      while (sit != kstaircase.end()) {
        if (sit->endtime <= currenttime) {
          sit2 = sit;
          ++sit;
          kstaircase.erase(sit2);
        } else {
          break;
        }
      }
    }
    void printjoinpairs(unsigned int count) {
      auto jpit = skyband.begin();
      unsigned int i = 0;
      for (; jpit != skyband.end() && i != count; ++jpit) {
        std::cout << i << ": (" << jpit->set1id << ", " << jpit->set2id << ", " << jpit->endtime << ", "
                  << jpit->similarity << ")" << std::endl;
        ++i;
      }
    }

    void report_topk(report_topk &skyband_reporter, const int current_window) const {
      skyband_reporter.report(skyband, k, current_window);
    }
  };
};

struct OptSkyband {
  struct SkyBand {
    struct Interval {
      int set1id;
      int set2id;
      double endtime;
      double similarity;
      Interval(unsigned int set1id, unsigned int set2id, double endtime, double similarity)
          : set1id(set1id), set2id(set2id), endtime(endtime), similarity(similarity) {
        assert(set1id > set2id);
      }
    };

    struct joinpairs_topk_order {};
    struct joinpairs_endtime_order {};
    typedef boost::multi_index::multi_index_container<
        Interval, boost::multi_index::indexed_by<
                      boost::multi_index::ranked_unique<
                          boost::multi_index::tag<joinpairs_topk_order>,
                          boost::multi_index::composite_key<
                              Interval, boost::multi_index::member<Interval, double, &Interval::similarity>,
                              boost::multi_index::member<Interval, double, &Interval::endtime>,
                              boost::multi_index::member<Interval, int, &Interval::set1id>,
                              boost::multi_index::member<Interval, int, &Interval::set2id> >,
                          boost::multi_index::composite_key_compare<std::greater<double>, std::greater<double>,
                                                                    std::less<int>, std::less<int> > >,
                      boost::multi_index::ranked_unique<
                          boost::multi_index::tag<joinpairs_endtime_order>,
                          boost::multi_index::composite_key<
                              Interval, boost::multi_index::member<Interval, double, &Interval::endtime>,
                              boost::multi_index::member<Interval, double, &Interval::similarity>,
                              boost::multi_index::member<Interval, int, &Interval::set1id>,
                              boost::multi_index::member<Interval, int, &Interval::set2id>

                              >,
                          boost::multi_index::composite_key_compare<std::less<double>, std::less<double>,
                                                                    std::greater<int>, std::greater<int> > > > >
        JoinPairs;

    JoinPairs joinpairs;

    unsigned int k;
    _Statistics &statistics;

    SkyBand(unsigned int k, _Statistics &statistics) : k(k), statistics(statistics) {}

    template <class C>
    void update(C &candidates) {
      // Nothing to do if candidates is empty
      if (candidates.size() == 0) {
        return;
      }
      long steps = 0;
      long overallsize = joinpairs.size() + candidates.size();
      update_real(candidates, steps, overallsize);
      statistics.stockadd.add(candidates.size());
      statistics.stocksize.record(joinpairs.size());
      statistics.stockoperations.record(double(steps) / overallsize);
    }

    template <class C>
    inline void update_real(C &candidates, long &steps, long & /* overallsize */) {
      Interval maxinsertendtime(1, 0, 0, 0);

      auto simcompare = joinpairs.template get<0>().value_comp();
      auto endtimecompare = joinpairs.template get<1>().value_comp();

      std::sort(candidates.begin(), candidates.end(), simcompare);
      auto firstint = *candidates.begin();
      auto bit = candidates.begin();

      // Ensure that k items are already inserted
      while (joinpairs.size() < k) {
        steps += 1;
        // candidates has at least one element
        assert(bit != candidates.end());
        joinpairs.insert(*bit);
        if (endtimecompare(maxinsertendtime, *bit)) {
          maxinsertendtime = *bit;
        }
        ++bit;
        if (bit == candidates.end()) {
          return;
        }
      }

      assert(joinpairs.size() >= k);

      auto simit = joinpairs.template get<0>().nth(k - 1);
      decltype(joinpairs.template get<1>().begin()) endit;

      // If firstint comes before the kth pair (simit), we start at the first aligned (pair/endtime)
      if (simcompare(firstint, *simit)) {
        endit = joinpairs.template get<1>().begin();
      } else {
        simit = joinpairs.template get<0>().lower_bound(joinpairs.template get<0>().key_extractor()(firstint));
        auto simrank = joinpairs.template get<0>().rank(simit);
        endit = joinpairs.template get<1>().nth(simrank - k + 1);
      }

      // Get first candidates item

      Interval endtime(1, 0, 0, 0);

      while (simit != joinpairs.template get<0>().end() &&
             (bit != candidates.end() || endtimecompare(*endit, maxinsertendtime))) {
        steps += 1;
#ifndef NDEBUG
        auto simrank = joinpairs.template get<0>().rank(simit);
        auto endrank = joinpairs.template get<1>().rank(endit) + k - 1;
        if (simrank != endrank) {
          std::cout << "simrank: " << simrank << ", endrank: " << endrank << std::endl;
          printjoinpairs();
          abort();
        }
#endif
        // Loop as long as
        while (bit != candidates.end() && simcompare(*bit, *simit)) {
          steps += 1;
          if (endtimecompare(*bit, endtime)) {
            ++bit;
            continue;
          }
          joinpairs.insert(*bit);
          --simit;
          if (endtimecompare(*bit, *endit)) {
            assert(joinpairs.template get<1>().begin() != endit);
            --endit;
          }
          if (endtimecompare(maxinsertendtime, *bit)) {
            maxinsertendtime = *bit;
          }
          ++bit;
        }
#ifndef NDEBUG
        simrank = joinpairs.template get<0>().rank(simit);
        endrank = joinpairs.template get<1>().rank(endit) + k - 1;
        if (simrank != endrank) {
          std::cout << "simrank: " << simrank << ", endrank: " << endrank << std::endl;
          // Algorithm::printjoinpairs(joinpairs);
          abort();
        }
#endif
        assert(joinpairs.template get<0>().rank(simit) == joinpairs.template get<1>().rank(endit) + k - 1);
        auto endtimeintervalit = joinpairs.template project<0>(endit);
        // if *endtimeintervalit comes after *simit in T'
        if (simcompare(*simit, *endtimeintervalit)) {
          ++endit;
          joinpairs.template get<0>().erase(endtimeintervalit);
        } else {
          endtime = *endit;
          ++endit;
          ++simit;
        }
      }
      --endit;
      while (bit != candidates.end()) {
        steps += 1;
        if (endtimecompare(*endit, *bit)) {
          joinpairs.insert(*bit);
          ++endit;
        }
        ++bit;
      }
    }

    void purge(double purgetime) noexcept {
      // Last, remove from joinpairs
      // Get iterator to first endtime to keep
      auto upper_jpit = joinpairs.template get<joinpairs_endtime_order>().upper_bound(purgetime);

      // Remove endtimes before iterator
      joinpairs.template get<joinpairs_endtime_order>().erase(joinpairs.template get<joinpairs_endtime_order>().begin(),
                                                              upper_jpit);
    }

    double threshold(double endtime) const noexcept {
      // Get threshold

      // Find endtime and its corresponding position (a)
      auto first_next_endtime = joinpairs.template get<joinpairs_endtime_order>().lower_bound(endtime);
      auto first_next_endtime_position = joinpairs.template get<joinpairs_endtime_order>().rank(first_next_endtime);

      // Compute position in the top-k index (b)
      unsigned int sim_order_pos = first_next_endtime_position + k - 1;

      // Get similarity lower bound from top-k index (c)
      if (sim_order_pos < joinpairs.size()) {
        auto interval_it = joinpairs.template get<joinpairs_topk_order>().nth(sim_order_pos);
        return interval_it->similarity;
      } else {
        // TODO: Should be made dependent on Similarity function used - 0 might not always be neutral value
        return 0;
      }
    }

    void printjoinpairs() {
      auto jpit = joinpairs.template get<0>().begin();
      unsigned int i = 0;
      for (; jpit != joinpairs.template get<0>().end(); ++jpit) {
        std::cout << i << ": (" << jpit->set1id << ", " << jpit->set2id << ", " << jpit->endtime << ", "
                  << jpit->similarity << ")" << std::endl;
        ++i;
      }
    }

    void report_topk(report_topk &skyband_reporter, const int current_window) const {
      skyband_reporter.report(joinpairs.template get<0>(), k, current_window);
    }
  };
};

#endif
