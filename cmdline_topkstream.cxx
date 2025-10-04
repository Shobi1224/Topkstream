#include "skyband.h"
#include "template_unroll.h"
#include "topkstream.h"
#include "topkstream_policies.h"

namespace {

using boost::mpl::vector;
using boost::mpl::vector2;
using boost::mpl::vector3;
using boost::mpl::vector4;
using boost::mpl::vector5;

typedef vector<Jaccard> Similarities;
typedef vector2<PosFilterDisabledPolicy, PosFilterEnabledPolicy> TopKStreamPosFilterPolicies;
typedef vector2<batchinsert, nobatchinsert> BatchInsertPolicies;
typedef vector3<CandidateGenOrigOrderPolicy, CandidateGenOptOrderPolicy, CandidateGenBruteForcePolicy>
    CandGenOrderPolicies;
typedef vector3<NaiveSkyband, GenSkyband, OptSkyband> SkybandPolicies;

struct Execute {
  struct algoParams {
    unsigned int k;
    double windowsize;
    std::string persettimingfn;
    report_topk &skyband_reporter;
  };
  template <class Class1, class Class2, class Class3, class Class4, class Class5>
  static std::unique_ptr<Algorithm> get_algo(std::vector<bool> &d1Pattern, std::vector<bool> &d2Pattern,
                                             std::vector<bool> &d3Pattern, std::vector<bool> &d4Pattern,
                                             std::vector<bool> &d5Pattern, unsigned int c1distance,
                                             unsigned int c2distance, unsigned int c3distance, unsigned int c4distance,
                                             unsigned int c5distance, algoParams algo_params) {
    if (d1Pattern[c1distance] && d2Pattern[c2distance] && d3Pattern[c3distance] && d4Pattern[c4distance] &&
        d5Pattern[c5distance]) {
      return std::make_unique<TopKStream<Class1, Class2, Class3, Class4, Class5>>(
          algo_params.k, algo_params.windowsize, algo_params.skyband_reporter, algo_params.persettimingfn);
    } else {
      return nullptr;
    }
  }
};
}  // namespace

std::unique_ptr<Algorithm> algo_topkstream(unsigned int k, double windowsize, report_topk &topk_reporter,
                                           std::string &persettimingfn, bool posfilter = true, bool nobatch = false,
                                           bool optorder = false, bool bruteforce = false,
                                           const std::string &skyband = "opt") {
  std::vector<bool> similarityPattern;
  std::vector<bool> posfilterPattern;
  std::vector<bool> batchPattern;
  std::vector<bool> orderPattern;
  std::vector<bool> skybandPattern;

  similarityPattern.resize(4);
  posfilterPattern.resize(3);
  batchPattern.resize(2);
  orderPattern.resize(3);
  skybandPattern.resize(3);

  similarityPattern[0] = true;

  if (posfilter) {
    posfilterPattern[1] = 1;
  } else {
    posfilterPattern[0] = 1;
  }

  if (nobatch) {
    batchPattern[1] = 1;
  } else {
    batchPattern[0] = 1;
  }

  if (optorder) {
    if (posfilter || bruteforce) {
      std::cerr << "--posfilter and --optorder cannot be combined" << std::endl;
      exit(1);
    }
    orderPattern[1] = 1;
  } else if (bruteforce) {
    orderPattern[2] = 1;
  } else {
    orderPattern[0] = 1;
  }

  if (skyband == "opt") {
    skybandPattern[2] = 1;
  } else if (skyband == "gen") {
    skybandPattern[1] = 1;
  } else if (skyband == "base") {
    skybandPattern[0] = 1;
  } else {
    std::cerr << "unknown skyband option: " << skyband << std::endl;
    exit(1);
  }

  Execute::algoParams algo_params{k, algo_params.windowsize = windowsize, persettimingfn, topk_reporter};

  return algo_template_unroll_d5::combine<Similarities, TopKStreamPosFilterPolicies, BatchInsertPolicies,
                                          CandGenOrderPolicies, SkybandPolicies,
                                          Execute>::Generate<>::get_algo(similarityPattern, posfilterPattern,
                                                                         batchPattern, orderPattern, skybandPattern,
                                                                         algo_params);
}
