#ifndef TOPKSTREAM_TOKENIZER_H
#define TOPKSTREAM_TOKENIZER_H

#define LINEBUFSIZE 8192

#include <algorithm>

struct tokenize_whitespace {
  const char* p;
  const char* b;
  bool isend;
  char curtoken[LINEBUFSIZE];

  inline tokenize_whitespace() : p(NULL), b(NULL), isend(true) {}

  void setline(const char* line) {
    p = line;
    while (*p == ' ' || *p == '\t' || *p == '\n') {
      p += 1;
    }
    b = p;
    isend = *p == 0;
  }

  char inline* next() {
    bool copied = false;
    while (true) {
      if (*p == ' ' || *p == '\t' || *p == 0 || *p == '\n') {
        if (p != b) {
          size_t len = std::min<size_t>(LINEBUFSIZE - 1, p - b);
          memcpy(curtoken, b, len);
          *(curtoken + len) = 0;
          copied = true;
        }
        if (*p == 0) {
          isend = true;
          break;
        }

        p += 1;
        b = p;
        continue;

      } else if (copied) {
        break;
      }

      ++p;
    }
    return curtoken;
  }

  inline bool end() { return isend; }
};

struct tokenize_qgram {
  const char* linep;
  unsigned int endhashstart;
  bool isend;
  const unsigned int gramlen;
  char curtoken[LINEBUFSIZE];

  inline tokenize_qgram(unsigned int gramlen) : linep(NULL), isend(true), gramlen(gramlen) {
    assert(gramlen < LINEBUFSIZE);
  }

  void setline(const char* line) {
    isend = false;
    linep = line;
    endhashstart = gramlen - 1;
    memset(curtoken, '#', gramlen);
    *(curtoken + gramlen) = 0;
  }

  const char inline* next() {
    assert(!isend);
    for (unsigned int i = 0; i < gramlen - 1; ++i) {
      *(curtoken + i) = *(curtoken + i + 1);
    }
    if (*linep != 0) {
      *(curtoken + gramlen - 1) = *linep;
      linep += 1;
    } else {
      *(curtoken + gramlen - 1) = '#';
      endhashstart -= 1;
    }
    isend = endhashstart == 0;

    return curtoken;
  }

  inline bool end() { return isend; }
};
#endif
