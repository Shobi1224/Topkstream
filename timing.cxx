#include "timing.h"

#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <iomanip>
#include <iostream>

struct timespec operator-(const struct timespec& ts1, const struct timespec& ts2) {
  struct timespec res;
  if (ts1.tv_sec >= 0 && ts2.tv_sec >= 0) {
    res.tv_sec = ts1.tv_sec - ts2.tv_sec;
    res.tv_nsec = ts1.tv_nsec - ts2.tv_nsec;
    if (res.tv_nsec < 0) {
      res.tv_nsec += 1000000000;
      res.tv_sec -= 1;
    }
  } else {
    assert("not implemented");
  }
  return res;
}

struct timespec operator+(const struct timespec& ts1, const struct timespec& ts2) {
  struct timespec res;
  if (ts1.tv_sec >= 0 && ts2.tv_sec >= 0) {
    res.tv_sec = ts1.tv_sec + ts2.tv_sec;
    res.tv_nsec = ts1.tv_nsec + ts2.tv_nsec;
    if (res.tv_nsec > 1000000000) {
      res.tv_nsec -= 1000000000;
      res.tv_sec += 1;
    }
  } else {
    assert("not implemented");
  }
  return res;
}

std::ostream& operator<<(std::ostream& os, const struct timespec& ts) {
  char prev;
  os << ts.tv_sec << ".";
  prev = os.fill('0');
  os << std::setw(9) << ts.tv_nsec;
  os.fill(prev);
  return os;
}

void cleantimespec(struct timespec& ts) { ts.tv_sec = ts.tv_nsec = 0; }

double Timing::Interval::getfloat() const { return time.tv_nsec / 1000000.0 + time.tv_sec * 1000.0; }

void Timing::enroll(Interval* interval) { intervals.push_back(interval); }

Timing::Interval* Timing::create_enroll(const std::string& descriptor) {
  Interval* interval = new Interval(descriptor);
  intervals.push_back(interval);
  return interval;
}

void Timing::Interval::start() {
  // getrusage data
#ifdef GETRUSAGE
  struct rusage ru;
  int ret = getrusage(RUSAGE_SELF, &ru);
  if (ret != 0) {
    perror("Timing call to getrusage");
    abort();
  }

  usertime_start = ru.ru_utime;
  systemtime_start = ru.ru_stime;
#else
  int ret = clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &time_start);
  if (ret != 0) {
    perror("Timing call to getrusage");
    abort();
  }
#endif
}

void Timing::Interval::stop() {
#ifdef GETRUSAGE
  // getrusage data

  struct rusage ru;
  int ret = getrusage(RUSAGE_SELF, &ru);
  if (ret != 0) {
    perror("Timing call to getrusage");
    abort();
  }
#else
  struct timespec tsnow;
  int ret = clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &tsnow);
  if (ret != 0) {
    perror("Timing call to getrusage");
    abort();
  }
#endif

#ifdef GETRUSAGE
  struct timeval systemres, userres, tmp;

  timersub(&ru.ru_utime, &usertime_start, &userres);
  timersub(&ru.ru_stime, &systemtime_start, &systemres);

  timeradd(&usertime, &userres, &tmp);
  usertime = tmp;

  timeradd(&systemtime, &systemres, &tmp);
  systemtime = tmp;

#else
  time = tsnow - time_start + time;
#endif
}

void Timing::Interval::reset() noexcept {
#ifdef GETRUSAGE
  timerclear(&usertime);
  timerclear(&systemtime);
#else
  cleantimespec(time);
#endif
}

Timing::Interval::Interval(const std::string& descriptor) : descriptor(descriptor) {
#ifdef GETRUSAGE
  timerclear(&usertime);
  timerclear(&systemtime);
#else
  cleantimespec(time);
#endif
}

Timing::~Timing() {
  std::vector<Interval*>::iterator tit = intervals.begin();
  for (; tit != intervals.end(); ++tit) {
    delete *tit;
  }
}

std::ostream& operator<<(std::ostream& os, const Timing& timing) {
  std::vector<Timing::Interval*>::const_iterator tit = timing.intervals.begin();
  for (; tit != timing.intervals.end(); ++tit) {
    os << std::setw(16) << (*tit)->descriptor << std::setw(14) << std::setprecision(10);
#ifdef GETRUSAGE
    unsigned int millisecs = (*tit)->usertime.tv_usec / 1000 + (*tit)->usertime.tv_sec * 1000 +
                             (*tit)->systemtime.tv_usec / 1000 + (*tit)->systemtime.tv_sec * 1000;
    os << millisecs;
#else
    os << (*tit)->getfloat();
#endif
    os << " ms" << std::endl;
  }
  return os;
}
