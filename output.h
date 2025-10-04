#pragma once

#include <boost/container_hash/hash.hpp>
#include <fstream>
#include <iomanip>
#include <utility>

#include "ska/bytell_hash_map.hpp"

struct report_topk {
  std::ofstream output;
  bool report_on{false};
  int only;
  int k;
  size_t outofties_count{0};
  struct pair_info {
    double similarity;
    int first_window;
    int last_window;
    int max_rank;
    int max_tie_rank;
    pair_info(double similarity, int first_window, int last_window)
        : similarity(similarity), first_window(first_window), last_window(last_window) {}
    bool operator<(const pair_info &p) const {
      return std::tie(similarity, first_window, last_window) < std::tie(p.similarity, p.first_window, p.last_window);
    }
  };
  ska::bytell_hash_map<std::pair<unsigned int, unsigned int>, pair_info,
                       boost::hash<std::pair<unsigned int, unsigned int>>>
      result_pairs;

  bool to_report() const { return report_on; }

  void record_pair(const unsigned int recordid1, const unsigned int recordid2, const double similarity,
                   const int current_window, int rank, int tie_rank) {
    auto key = std::make_pair(std::max(recordid1, recordid2), std::min(recordid1, recordid2));
    auto ret = result_pairs.emplace(key, pair_info(similarity, current_window, current_window));
    if (!ret.second) {
      ret.first->second.last_window = current_window;
      ret.first->second.max_rank = std::min(ret.first->second.max_rank, rank);
      ret.first->second.max_tie_rank = std::min(ret.first->second.max_tie_rank, tie_rank);
    } else {
      ret.first->second.max_rank = rank;
      ret.first->second.max_tie_rank = tie_rank;
    }
  }

  template <class JoinPairs>
  inline void report(const JoinPairs &join_pairs, int k, unsigned int current_window) {
    if (!to_report()) {
      return;
    }
    int count = 0;
    unsigned int last_tie_start = 1;
    bool tiemode = false;
    double curtiesim = 0;
    for (const auto &p : join_pairs) {
      count++;
      if (tiemode && p.similarity != curtiesim) {
        break;
      }
      if (p.similarity != curtiesim) {
        last_tie_start = count;
      }
      record_pair(p.set1id, p.set2id, p.similarity, current_window, count, last_tie_start);
      if (count == k) {
        if (tiemode) {
          outofties_count += 1;
        }

        break;
      }
      if (count == only) {
        tiemode = true;
        curtiesim = p.similarity;
      }
    }
  }

  report_topk(const std::string &outfile, int only, int k) : only(only), k(k) {
    if (!outfile.empty()) {
      output.open(outfile);
      output << std::setprecision(20);
      report_on = true;
    }
  }

  ~report_topk() {
    if (report_on) {
      std::vector<decltype(result_pairs)::value_type> pairs_list(result_pairs.begin(), result_pairs.end());
      std::sort(pairs_list.begin(), pairs_list.end());
      for (const auto &m : pairs_list) {
        output << m.first.first << " " << m.first.second << " " << m.second.similarity << " " << m.second.first_window
               << " " << m.second.last_window << " " << m.second.max_rank << " " << m.second.max_tie_rank << std::endl;
      }
      output << "out of ties " << outofties_count << " times" << std::endl;
      output.close();
    }
  }
};
