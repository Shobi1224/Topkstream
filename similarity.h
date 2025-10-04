#ifndef SSJ_SIMILARITY_H
#define SSJ_SIMILARITY_H

#include <climits>
#include <cmath>

#define PMAXSIZE_EPS 1e-10
#define HAMMING_EPS 1e-10

template <typename Similarity>
class GenericSimilarity {
 public:
  typedef typename Similarity::threshold_type threshold_type;

  inline static unsigned int maxprefix(unsigned int len, threshold_type threshold) {
    return std::min(len, len - minsize(len, threshold) + 1);
  }

  inline static unsigned int midprefix(unsigned int len, threshold_type threshold) {
    return std::min(len, len - minoverlap(len, len, threshold) + 1);
  }

  inline static unsigned int minoverlap(unsigned int len1, unsigned int len2, threshold_type threshold) {
    return std::min(len2, std::min(len1, Similarity::minoverlap(len1, len2, threshold)));
  }

  inline static unsigned int minsize(unsigned int len, threshold_type threshold) {
    return Similarity::minsize(len, threshold);
  }

  inline static double minsize_orig(unsigned int len, threshold_type threshold) {
    return Similarity::minsize_orig(len, threshold);
  }

  inline static unsigned int maxsize(unsigned int len, threshold_type threshold) {
    return Similarity::maxsize(len, threshold);
  }

  inline static double maxsize_orig(unsigned int len, threshold_type threshold) {
    return Similarity::maxsize_orig(len, threshold);
  }

  inline static unsigned int maxsize(unsigned int len, unsigned int pos, threshold_type threshold) {
    return Similarity::maxsize(len, pos, threshold);
  }

  inline static threshold_type computesim(unsigned int len1, unsigned int len2, unsigned int overlap) {
    return Similarity::computesim(len1, len2, overlap);
  }

  inline static unsigned int hammingMax_cont(unsigned int len1, threshold_type len2, threshold_type threshold) {
    return (unsigned int)(floor(len1 + len2 - 2 * Similarity::minoverlap_orig(len1, len2, threshold) + HAMMING_EPS));
  }

  inline static threshold_type upperbound_probe(unsigned int len, unsigned int position) {
    unsigned int removerlap = len - position;
    return Similarity::computesim(len, removerlap, removerlap);
  }

  inline static threshold_type upperbound_access(unsigned int len1, unsigned int len2, unsigned int pos1,
                                                 unsigned int pos2) {
    return Similarity::upperbound_access_internal(1.0 - (pos1 - 1.0) / len1, 1.0 - (pos2 - 1.0) / len2);
  }

  inline static threshold_type upperbound_index(unsigned int len1, unsigned int position) {
    auto removerlap = len1 - position;
    return Similarity::computesim(len1, len1, removerlap);
  }
};

class JaccardSimilarity {
 public:
  typedef double threshold_type;
  inline static unsigned int minoverlap(unsigned int len1, unsigned int len2, double threshold) {
    return (unsigned int)(ceil((len1 + len2) * threshold / (1 + threshold)));
  }

  inline static double minoverlap_orig(unsigned int len1, unsigned int len2, double threshold) {
    return (len1 + len2) * threshold / (1 + threshold);
  }

  inline static unsigned int minsize(unsigned int len, double threshold) {
    return (unsigned int)(ceil(threshold * len));
  }

  inline static double minsize_orig(unsigned int len, double threshold) { return threshold * len; }

  inline static unsigned int maxsize(unsigned int len, double threshold) { return (unsigned int)((len / threshold)); }

  inline static double maxsize_orig(unsigned int len, double threshold) { return len / threshold; }

  inline static unsigned int maxsize(unsigned int len, unsigned int pos, double threshold) {
    return (unsigned int)((len - ((1.0 - PMAXSIZE_EPS) + threshold) * pos) / threshold);
  }

  inline static double computesim(unsigned int len1, unsigned int len2, unsigned int overlap) {
    return ((double)overlap) / (len1 + len2 - overlap);
  }

  inline static double upperbound_access_internal(double probe, double ind) {
    return probe * ind / (probe + ind - probe * ind);
  }
};

class CosineSimilarity {
 public:
  typedef double threshold_type;
  inline static unsigned int minoverlap(unsigned int len1, unsigned int len2, double threshold) {
    return (unsigned int)ceil(threshold * sqrt(len1 * len2));
  }

  inline static double minoverlap_orig(unsigned int len1, unsigned int len2, double threshold) {
    return threshold * sqrt(len1 * len2);
  }

  inline static unsigned int minsize(unsigned int len, double threshold) {
    return (unsigned int)(ceil(threshold * threshold * len));
  }

  inline static double minsize_orig(unsigned int len, double threshold) { return threshold * threshold * len; }

  inline static unsigned int maxsize(unsigned int len, double threshold) {
    return (unsigned int)(len / (threshold * threshold));
  }

  inline static double maxsize_orig(unsigned int len, double threshold) { return len / (threshold * threshold); }

  inline static unsigned int maxsize(unsigned int len, unsigned int pos, double threshold) {
    return (unsigned int)(PMAXSIZE_EPS + (len * len - 2 * len * pos + pos * pos) / (len * threshold * threshold));
  }
};

class DiceSimilarity {
 public:
  typedef double threshold_type;
  inline static unsigned int minoverlap(unsigned int len1, unsigned int len2, double threshold) {
    return (unsigned int)ceil(threshold * (len1 + len2) / 2);
  }

  inline static double minoverlap_orig(unsigned int len1, unsigned int len2, double threshold) {
    return threshold * (len1 + len2) / 2;
  }

  inline static unsigned int minsize(unsigned int len, double threshold) {
    return (unsigned int)(ceil(threshold * len / (2 - threshold)));
  }

  inline static unsigned int minsize_orig(unsigned int len, double threshold) {
    return threshold * len / (2 - threshold);
  }

  inline static unsigned int maxsize(unsigned int len, double threshold) {
    return (unsigned int)((2 - threshold) * len / threshold);
  }

  inline static double maxsize_orig(unsigned int len, double threshold) { return (2 - threshold) * len / threshold; }

  inline static unsigned int maxsize(unsigned int len, unsigned int pos, double threshold) {
    return (unsigned int)(((2 - threshold) * len - (2 - PMAXSIZE_EPS) * pos) / threshold);
  }
};

class HammingSimilarity {
 public:
  typedef unsigned int threshold_type;
  inline static unsigned int minoverlap(unsigned int len1, unsigned int len2, threshold_type threshold) {
    // Ensure that minoverlap is at least 1
    if (len1 + len2 > threshold) {
      // the + 1 is there to avoid a float cast and a ceil on the whole term
      return (len1 + len2 - threshold + 1) / 2;
    } else {
      return 1;
    }
  }
  inline static unsigned int minoverlap_orig(unsigned int len1, unsigned int len2, threshold_type threshold) {
    return minoverlap(len1, len2, threshold);
  }

  inline static unsigned int minsize(unsigned int len, threshold_type threshold) {
    return len > threshold ? len - threshold : 1;
  }

  inline static unsigned int minsize_orig(unsigned int len, threshold_type threshold) {
    return len > threshold ? len - threshold : 1;
  }

  inline static unsigned int maxsize(unsigned int len, threshold_type threshold) { return len + threshold; }

  inline static unsigned int maxsize_orig(unsigned int len, threshold_type threshold) {
    // this is the same as maxsize
    return maxsize(len, threshold);
  }

  inline static unsigned int maxsize(unsigned int len, unsigned int pos, threshold_type threshold) {
    return len + threshold - 2 * pos;
  }
};

class OverlapSimilarity {
 public:
  typedef unsigned int threshold_type;
  inline static unsigned int minoverlap(unsigned int /*len1*/, unsigned int /*len2*/, threshold_type threshold) {
    return threshold;
  }
  inline static unsigned int minoverlap_orig(unsigned int len1, unsigned int len2, threshold_type threshold) {
    return minoverlap(len1, len2, threshold);
  }

  inline static unsigned int minsize(unsigned int /*len*/, threshold_type threshold) { return threshold; }

  inline static unsigned int minsize_orig(unsigned int len, threshold_type threshold) {
    return minsize(len, threshold);
  }

  inline static unsigned int maxsize(unsigned int /*len*/, threshold_type /*threshold*/) { return INT_MAX; }

  inline static unsigned int maxsize_orig(unsigned int len, threshold_type threshold) {
    // this is the same as maxsize
    return maxsize(len, threshold);
  }

  inline static unsigned int maxsize(unsigned int len, unsigned int /*pos*/, threshold_type threshold) {
    return maxsize(len, threshold);
  }
};

typedef GenericSimilarity<JaccardSimilarity> Jaccard;

#endif
