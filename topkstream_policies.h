#ifndef TOPKSTREAM_POLICIES_H
#define TOPKSTREAM_POLICIES_H

#include "verify.h"

class PosFilterEnabledPolicy {
 public:
  struct InvIndexField {
    unsigned int position;
  };
  struct CandidatesField {
    unsigned int p1;
    unsigned int p2;
  };

  template <class T>
  inline static unsigned int computeoverlap(const T& t1, const T& t2, unsigned int minoverlap,
                                            CandidatesField& candidatesfield, unsigned int foundoverlap) {
    return overlappair(t1, t2, minoverlap, candidatesfield.p1 + 1, candidatesfield.p2 + 1, foundoverlap);
  }
  inline static void fillinvindexfield(InvIndexField& invindexfield, unsigned int position) {
    invindexfield.position = position;
  }

  inline static void saveprobepos(CandidatesField& candidatesfield, unsigned int position) {
    candidatesfield.p1 = position;
  }

  inline static void copyIndex2Candidate(const InvIndexField& invindexfield, CandidatesField& candidatesfield) {
    candidatesfield.p2 = invindexfield.position;
  }
};

class PosFilterDisabledPolicy {
 public:
  struct InvIndexField {};
  struct CandidatesField {};

  template <class T>
  inline static unsigned int computeoverlap(const T& t1, const T& t2, unsigned int minoverlap,
                                            CandidatesField& /*candidatesfield*/, unsigned int /*foundoverlap*/) {
    return overlappair(t1, t2, minoverlap, 0, 0, 0);
  }
  inline static void fillinvindexfield(InvIndexField& /*invindexfield*/, unsigned int /*position*/) {}

  inline static void saveprobepos(CandidatesField& /*candidatesfield*/, unsigned int /*position*/) {}

  inline static void copyIndex2Candidate(const InvIndexField& /*invindexfield*/, CandidatesField& /*candidatesfield*/) {
  }
};

#endif
