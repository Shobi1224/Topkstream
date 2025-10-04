#ifndef TOPKSTREAM_STATISTICS_H
#define TOPKSTREAM_STATISTICS_H

#include <algorithm>
#include <iomanip>
#include <iostream>
#include <ostream>
#include <sstream>

#ifdef NO_STAT_COUNTERS
struct RealIncreaser {
  template <class T>
  inline static void inc(T) {}
  template <class T>
  inline static void add(T, T) {}
  template <class T>
  inline static void set(T& val, T a) {}
};
#else
struct RealIncreaser {
  template <class T>
  inline static void inc(T& val) {
    val += 1;
  }
  template <class T>
  inline static void add(T& val, T a) {
    val += a;
  }
  template <class T>
  inline static void set(T& val, T a) {
    val = a;
  }
};
#endif

template <typename Increaser>
class Statistics {
 public:
  struct StatItem {
    unsigned long value;
    inline void inc() { Increaser::inc(value); }
    inline void add(unsigned long a) { Increaser::add(value, a); }
    StatItem() : value(0) {}
  };

  struct StatAvgItem {
    unsigned long sum;
    unsigned long count;
    unsigned long min;
    unsigned long max;
    inline void record(unsigned long a) {
      Increaser::inc(count);
      Increaser::add(sum, a);
      Increaser::set(min, std::min(min, a));
      Increaser::set(max, std::max(max, a));
    }
    StatAvgItem() : sum(0), count(0), min(INT_MAX), max(0) {}
  };

  struct StatAvgFloatItem {
    double sum;
    unsigned long count;
    double min;
    double max;
    inline void record(double a) {
      Increaser::inc(count);
      Increaser::add(sum, a);
      Increaser::set(min, std::min(min, a));
      Increaser::set(max, std::max(max, a));
    }
    StatAvgFloatItem() : sum(0), count(0), min(INT_MAX), max(0) {}
  };

  struct StatItem universeSize;
  struct StatItem lookups;
  struct StatItem preCandidates;
  struct StatItem candidates;
  struct StatItem stockadd;
  struct StatItem invlistdelete;

  struct StatAvgItem stocksize;
  struct StatAvgItem windowsize;

  struct StatAvgFloatItem stockoperations;

  template <class T>
  static inline void printitem_abstract(const std::string& descr, const T& item) {
    if (item.sum != 0) {
      std::cout << std::setw(20) << descr + "sum" << std::setw(14) << item.sum << std::endl;
    }
    if (item.count != 0) {
      std::cout << std::setw(20) << descr + "count" << std::setw(14) << item.count << std::endl;
      std::cout << std::setw(20) << descr + "avg" << std::setw(14) << (0.0 + item.sum) / item.count << std::endl;
    }
    if (item.min != INT_MAX) {
      std::cout << std::setw(20) << descr + "min" << std::setw(14) << item.min << std::endl;
    }
    if (item.max != 0) {
      std::cout << std::setw(20) << descr + "max" << std::setw(14) << item.max << std::endl;
    }
  }

  static inline void printitem(const std::string& descr, const StatAvgItem& item) { printitem_abstract(descr, item); }

  static inline void printitem(const std::string& descr, const StatAvgFloatItem& item) {
    printitem_abstract(descr, item);
  }

  static inline void printitem(const std::string& descr, const StatItem& item) {
    if (item.value != 0) {
      std::cout << std::setw(20) << descr << std::setw(14) << item.value << std::endl;
    }
  }

  friend std::ostream& operator<<(std::ostream& os, const Statistics<Increaser>& statistics) {
    std::cout << "Statistics:" << std::endl;
    printitem("universeSize", statistics.universeSize);
    printitem("lookups", statistics.lookups);
    printitem("preCandidates", statistics.preCandidates);
    printitem("candidates", statistics.candidates);
    printitem("stocksize", statistics.stocksize);
    printitem("windowsize", statistics.windowsize);
    printitem("invlistdelete", statistics.invlistdelete);
    printitem("stockadd", statistics.stockadd);
    printitem("stockoperations", statistics.stockoperations);

    return os;
  }
};

typedef Statistics<RealIncreaser> _Statistics;

#endif
