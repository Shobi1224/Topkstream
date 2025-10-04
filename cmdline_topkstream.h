#pragma once

#include "algorithm.h"

std::unique_ptr<Algorithm> algo_topkstream(unsigned int k, double windowsize, report_topk &topk_reporter,
                                           std::string &persettimingfn, bool posfilter = true, bool nobatch = false,
                                           bool optorder = false, bool bruteforce = false,
                                           const std::string &skyband = "opt");
