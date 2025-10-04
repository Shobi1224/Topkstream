#pragma once

#include <fstream>
#include <limits>

#include "algorithm.h"
#include "data.h"
#include "ska/bytell_hash_map.hpp"

const int MAX_INT = std::numeric_limits<int>::max();

using StrTokenIntHashMap = ska::bytell_hash_map<std::string, unsigned int>;

struct add_original_int_records {
  decltype(Record::tokens) tokens;
  double starttime;
  Algorithm& algo;

  add_original_int_records(Algorithm& algo) : algo(algo) {}

  void inline update(const char* token) {
    unsigned long tokenintval = atoi(token);
    tokens.push_back(tokenintval);
  }

  void inline nextrecord() {
    algo.addrecord(Record{std::move(tokens), starttime});
    tokens = decltype(tokens){};
  }

  void settime(double appearance_time) { starttime = appearance_time; }
};

struct token_occurrence {
  std::string token;
  unsigned int occurrence;
  token_occurrence(const std::string& token, unsigned int occurrence = 1) : token(token), occurrence(occurrence) {}
  token_occurrence() {}
};

struct eq_token_occurrence {
  bool operator()(const token_occurrence& s1, const token_occurrence& s2) const {
    return (&s1 == &s2) || (s1.token == s2.token && s1.occurrence == s2.occurrence);
  }
};

struct hash_token_occurrence {
  size_t operator()(const token_occurrence& s1) const {
    auto tokenhash = std::hash<std::string>()(s1.token);
    return ((tokenhash << 5) - tokenhash) ^ std::hash<unsigned int>()(s1.occurrence);
  }
};

using TokenOccurrenceToIntMap =
    ska::bytell_hash_map<token_occurrence, unsigned int, hash_token_occurrence, eq_token_occurrence>;

struct add_string_records {
  StrTokenIntHashMap tokenpersetcounter;
  TokenOccurrenceToIntMap tokentointmap1;
  TokenOccurrenceToIntMap tokentointmap2;
  TokenOccurrenceToIntMap* curmap;
  TokenOccurrenceToIntMap* lastmap;
  decltype(Record::tokens) tokens;
  double starttime;
  unsigned int dec;
  double lastmapswitch;

  Algorithm& algo;

  add_string_records(Algorithm& algo) : dec(INT_MAX - 2), lastmapswitch(0), algo(algo) {
    curmap = &tokentointmap1;
    lastmap = &tokentointmap2;
    // Push a token that occurs 0 times in indexed sets (for foreign join)
  }

  void inline update(const char* token) {
    std::string tokenstr(token);
    // Get number of occurrences so far in set
    unsigned long occurrence = 0;
    StrTokenIntHashMap::iterator it = tokenpersetcounter.find(tokenstr);
    if (it != tokenpersetcounter.end()) {
      occurrence = it->second;
      it->second += 1;
    } else {
      tokenpersetcounter[tokenstr] = 1;
    }
    // check old map
    token_occurrence tok(tokenstr, occurrence);
    auto tooldit = lastmap->find(tok);
    unsigned long candtokenint = dec;
    if (tooldit != lastmap->end()) {
      candtokenint = tooldit->second;
    }
    // Try to insert
    auto toitbool = curmap->insert(std::make_pair(tok, candtokenint));
    // If succeeded and value is not from old map, decrement dec
    if (toitbool.second && tooldit == lastmap->end()) {
      assert(toitbool.first->second == dec);
      dec -= 1;
      algo.statistics.universeSize.inc();
    } else {
      assert(toitbool.first->second != dec);
    }
    // Get token id
    unsigned long uniquetokenint = toitbool.first->second;

    // Add to record
    tokens.push_back(uniquetokenint);
  }

  void inline nextrecord() {
    sort(tokens.begin(), tokens.end());
    algo.addrecord(Record{std::move(tokens), starttime});
    tokens = decltype(tokens){};
    tokenpersetcounter.clear();
  }

  void settime(double appearance_time) {
    starttime = appearance_time;
    if (lastmapswitch + algo.getwindowsize() < algo.getcurrenttime()) {
      lastmapswitch = algo.getcurrenttime();
      TokenOccurrenceToIntMap* tmpmap;
      lastmap->clear();
      tmpmap = curmap;
      curmap = lastmap;
      lastmap = tmpmap;
    }
  }
};

template <class AddIntRecord>
struct ParseToInt {
  Algorithm& algo;

  ParseToInt(Algorithm& algo) : algo{algo} {}

  std::ifstream inputfile;

  template <typename Tokenizer>
  void start(const std::string& filename, Tokenizer& tokenizer, unsigned int recordscount = MAX_INT) {
    inputfile.open(filename.c_str());

    if (!inputfile.is_open()) {
      perror("could not open file");
      abort();
    }
    if (recordscount == 0) {
      return;
    }
    cont(tokenizer, recordscount);
  }

  template <typename Tokenizer>
  bool cont(Tokenizer& tokenizer, unsigned int recordscount = MAX_INT) {
    std::string line;

    AddIntRecord air{algo};
    bool added = false;

    while (getline(inputfile, line)) {
      added = true;
      tokenizer.setline(line.c_str());

      const char* time = tokenizer.next();
      double appearance_time = atof(time);
      air.settime(appearance_time);

      while (!tokenizer.end()) {
        const char* token = tokenizer.next();
        air.update(token);
      }
      air.nextrecord();
      recordscount -= 1;
      if (recordscount == 0) {
        break;
      }
    }
    return added;
  }
};
