#ifndef SSJ_VERIFY_H
#define SSJ_VERIFY_H

#ifndef LONG_VERIFICATION
template <typename T>
unsigned int inline overlappair(const T& r1, const T& r2, const unsigned int overlapthres, const unsigned int posr1 = 0,
                                const unsigned int posr2 = 0, unsigned int foundoverlap = 0) {
  unsigned int maxr1 = r1.size() - posr1 + foundoverlap;
  unsigned int maxr2 = r2.size() - posr2 + foundoverlap;

  typedef typename T::const_iterator token_iterator;
  token_iterator r1it = std::next(r1.begin(), posr1);
  token_iterator r2it = std::next(r2.begin(), posr2);

  while (maxr1 >= overlapthres && maxr2 >= overlapthres && foundoverlap < overlapthres) {
    if (*r1it == *r2it) {
      ++r1it;
      ++r2it;
      ++foundoverlap;
    } else if (*r1it < *r2it) {
      ++r1it;
      --maxr1;
    } else {
      ++r2it;
      --maxr2;
    }
  }

  if (maxr1 < overlapthres || maxr2 < overlapthres) {
    return 0;
  }

  while (r1it != r1.end() && r2it != r2.end()) {
    if (*r1it == *r2it) {
      ++r1it;
      ++r2it;
      ++foundoverlap;
    } else if (*r1it < *r2it) {
      ++r1it;
    } else {
      ++r2it;
    }
  }

  return foundoverlap;
}

struct overlap_nextmatch {
  unsigned int overlap;
  unsigned int nextmatch1;
  unsigned int nextmatch2;
  overlap_nextmatch(unsigned int overlap, unsigned int nextmatch1, unsigned int nextmatch2)
      : overlap(overlap), nextmatch1(nextmatch1), nextmatch2(nextmatch2) {}
};

template <typename T>
inline overlap_nextmatch overlappair_pos(const T& r1, const T& r2, const unsigned int overlapthres,
                                         const unsigned int posr1 = 0, const unsigned int posr2 = 0,
                                         unsigned int foundoverlap = 0) {
  unsigned int maxr1 = r1.size() - posr1 + foundoverlap;
  unsigned int maxr2 = r2.size() - posr2 + foundoverlap;

  typedef typename T::const_iterator token_iterator;
  token_iterator r1it = std::next(r1.begin(), posr1);
  token_iterator r2it = std::next(r2.begin(), posr2);
  bool nextmatch = false;

  overlap_nextmatch to_return(0, INT_MAX, INT_MAX);

  while (maxr1 >= overlapthres && maxr2 >= overlapthres && foundoverlap < overlapthres) {
    if (*r1it == *r2it) {
      if (!nextmatch) {
        nextmatch = true;
        to_return.nextmatch1 = r1it - r1.begin();
        to_return.nextmatch2 = r2it - r2.begin();
      }
      ++r1it;
      ++r2it;
      ++foundoverlap;
    } else if (*r1it < *r2it) {
      ++r1it;
      --maxr1;
    } else {
      ++r2it;
      --maxr2;
    }
  }

  // cannot match - stop evaluation
  if (maxr1 < overlapthres || maxr2 < overlapthres) {
    return to_return;
  }

  // match - need to continue to find the the real overlap
  while (r1it != r1.end() && r2it != r2.end()) {
    if (*r1it == *r2it) {
      if (!nextmatch) {
        nextmatch = true;
        to_return.nextmatch1 = r1it - r1.begin();
        to_return.nextmatch2 = r2it - r2.begin();
      }
      ++r1it;
      ++r2it;
      ++foundoverlap;
    } else if (*r1it < *r2it) {
      ++r1it;
    } else {
      ++r2it;
    }
  }

  to_return.overlap = foundoverlap;
  return to_return;
}

#else

template <typename T>
bool inline verifypair(const T& r1, const T& r2, unsigned int overlapthres, unsigned int posr1 = 0,
                       unsigned int posr2 = 0, unsigned int foundoverlap = 0) {
  unsigned int sizer1 = r1.size();
  unsigned int sizer2 = r2.size();

  unsigned int steps = 0;

  while (posr1 < sizer1 && posr2 < sizer2) {
    ++steps;
    if (r1[posr1] == r2[posr2]) {
      ++posr1;
      ++posr2;
      ++foundoverlap;
    } else if (r1[posr1] < r2[posr2]) {
      ++posr1;
    } else {
      ++posr2;
    }
  }
  if (foundoverlap >= overlapthres) {
    extStatistics.verifyTrueSteps.add(steps);
    if (steps == 0) {
      extStatistics.verifyLoop0True.inc();
    }
  } else {
    extStatistics.verifyFalseSteps.add(steps);
    if (steps == 0) {
      extStatistics.verifyLoop0False.inc();
    }
  }
  return foundoverlap >= overlapthres;
}
#endif /* LONG_VERIFICATION */

#endif /* SSJ_VERIFY_H */
