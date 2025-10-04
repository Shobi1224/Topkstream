#pragma once

#include "algorithm.h"

std::unique_ptr<Algorithm> algo_topkstream_static(unsigned int k, double windowsize, report_topk& topk_reporter,
                                                  std::string& persettimingfn);

std::unique_ptr<Algorithm> algo_topkstream_static(unsigned int k, double windowsize, report_topk& topk_reporter,
                                                  const unsigned long batchsize);
