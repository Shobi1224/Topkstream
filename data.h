#ifndef TOPKSTREAM_DATA_H
#define TOPKSTREAM_DATA_H

#include <string>
#include <vector>

using token_type = unsigned long;

struct Record {
  Record(std::vector<token_type> &&tokens, double starttime) : tokens{std::move(tokens)}, starttime{starttime} {}
  std::vector<token_type> tokens;
  double starttime;
  double endtime;
};

#endif
