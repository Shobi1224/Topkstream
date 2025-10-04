#ifndef TOPKSTREAM_TIMING_H
#define TOPKSTREAM_TIMING_H

#include <sys/resource.h>
#include <sys/time.h>
#include <time.h>

#include <string>
#include <vector>

class Timing {
 public:
  struct Interval {
    std::string descriptor;
#ifdef GETRUSAGE
    struct timeval usertime;
    struct timeval usertime_start;
    struct timeval systemtime;
    struct timeval systemtime_start;
#else
    struct timespec time;
    struct timespec time_start;
#endif
    Interval(const std::string& descriptor);
    double getfloat() const;
    void start();
    void stop();
    void reset() noexcept;
  };

 protected:
  std::vector<Interval*> intervals;

 public:
  Interval* create_enroll(const std::string& descriptor);
  void enroll(Interval* interval);
  ~Timing();
  friend std::ostream& operator<<(std::ostream& os, const Timing& timing);
};

#endif
