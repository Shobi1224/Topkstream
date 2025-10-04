#include "topkstream_static.h"

std::unique_ptr<Algorithm> algo_topkstream_static(unsigned int k, double windowsize, report_topk& topk_reporter,
                                                  std::string& persettimingfn) {
  return std::make_unique<TopKStreamStatic>(k, windowsize, topk_reporter, persettimingfn);
}

std::unique_ptr<Algorithm> algo_topkstream_static(unsigned int k, double windowsize, report_topk& topk_reporter,
                                                  const unsigned long batchsize) {
  return std::make_unique<TopKStreamStatic>(k, windowsize, topk_reporter, batchsize);
}
