#include <signal.h>

#include <boost/program_options.hpp>
#include <iostream>

#include "GitSHA1.h"
#include "input.h"
#include "output.h"
#include "statistics.h"
#include "timing.h"
#include "tokenizer.h"

// Algorithms
#include "cmdline_topkstream.h"
#include "cmdline_topkstream_static.h"

// signal handler for SIGXCPU

void termination_handler(int /*signum*/) {
  std::cout << "Received interrupt - listing results so far" << std::endl;

  std::cout << "Aborting now due to interrupt SIGXCPU" << std::endl;

  exit(5);  
}

namespace po = boost::program_options;

int main(int argc, char** argv) {
  // Declare the supported options.
  po::options_description desc("Allowed options");
  std::string skyband;
  // clang-format off
  desc.add_options()
    ("help", "produce help message")
    ("timings", "output timings")
    ("statistics", "output statistics")
    ("continuous-memory", po::value<std::string>(), "continuous memory consumption")
    ("algorithm", po::value<std::string>(), "Algorithm (topkstream_simple)")
    ("k", po::value<unsigned int>(), "k")
    ("windowsize", po::value<double>(), "size (in time) of the window)")
    ("input", po::value<std::string>(), "file, each line a record")
    ("whitespace", "preprocess input: split by whitespace")
    ("qgram", po::value<unsigned int>(), "preprocess input: create q-grams of length q")
    ("preprocwindow", po::value<unsigned int>(), "preprocessing window")
    ("persettiming", po::value<std::string>(), "Output the timing needed per set")
    ("report-topk", po::value<std::string>()->default_value(""), "Output all pairs ever in the skyband")
    ("report-only", po::value<unsigned int>(), "report only N number of pairs (+ all ties up to N)")
    ("batchsize", po::value<unsigned long>(), "batch size for mini batches (topkstream_static only)")
    ("skyband", po::value<std::string>(&skyband)->default_value("opt"), "Skyband type (default: opt, only for topkstream algo)")
    ("posfilter", "use positional filter")
    ("nobatch", "topkstream: disable batch insert of candidates")
    ("optorder", "topkstream: order tokens by associated list size")
    ("bruteforce", "topkstream: use brute force candidate generation")
    ("cosine", "use cosine similarity")
    ("dice", "use dice similarity")
    ("hamming", "use hamming similarity")
    ("overlap", "use overlap similarity")
    ("jaccard", "use jaccard similarity (default)")
    ("version", "output version information (git SHA1)")
    ;
  // clang-format on

  po::positional_options_description p;
  p.add("algorithm", 1);
  p.add("input", 1);
  p.add("k", 1);
  p.add("windowsize", 1);

  po::variables_map vm;
  po::store(po::command_line_parser(argc, argv).options(desc).positional(p).run(), vm);
  po::notify(vm);

  // START signal handling
  struct sigaction new_action;

  /* Set up the structure to specify the new action. */
  new_action.sa_handler = termination_handler;
  sigemptyset(&new_action.sa_mask);
  new_action.sa_flags = 0;
  sigaction(SIGXCPU, &new_action, NULL);

  if (vm.count("version")) {
    std::cout << g_GIT_SHA1 << std::endl;
    return 0;
  }

  if (vm.count("help")) {
    std::cout << desc << "\n";
    return 0;
  }

  if (!vm.count("algorithm")) {
    std::cout << "algorithm was not specified " << std::endl;
    std::cout << desc << "\n";
    return 1;
  }

  if (!vm.count("k")) {
    std::cout << "k was not specified " << std::endl;
    std::cout << desc << "\n";
    return 1;
  }
  if (!vm.count("windowsize")) {
    std::cout << "windowsize was not specified " << std::endl;
    std::cout << desc << "\n";
    return 1;
  }
  if (!vm.count("input")) {
    std::cout << "inputfile was not specified " << std::endl;
    std::cout << desc << "\n";
    return 1;
  }

  std::string persettimingfn;
  if (vm.count("persettiming")) {
    persettimingfn = vm["persettiming"].as<std::string>();
  }

  unsigned int k = vm["k"].as<unsigned int>();
  double windowsize = vm["windowsize"].as<double>();

  std::unique_ptr<Algorithm> algo;

  // get requested algorithm
  std::string algorithm = vm["algorithm"].as<std::string>();

  std::string report_topk_file = vm["report-topk"].as<std::string>();
  int report_only = k;
  if (vm.count("report-only")) {
    report_only = vm["report-only"].as<unsigned int>();
  }

  report_topk topk_reporter(report_topk_file, report_only, k);

  if (algorithm == "topkstream_static") {
    if (vm.count("persettiming")) {
      if (vm.count("batchsize")) {
        throw std::runtime_error("topkstream_static: persettiming and batchsize cannot be combined");
      }
      algo = algo_topkstream_static(k, windowsize, topk_reporter, persettimingfn);
    } else {
      unsigned long batchsize = 1;
      if (vm.count("batchsize")) {
        batchsize = vm["batchsize"].as<unsigned long>();
      }
      algo = algo_topkstream_static(k, windowsize, topk_reporter, batchsize);
    }
  } else if (algorithm == "topkstream") {
    algo = algo_topkstream(k, windowsize, topk_reporter, persettimingfn, vm.count("posfilter"), vm.count("nobatch"),
                           vm.count("optorder"), vm.count("bruteforce"), skyband);
  } else {
    std::cerr << "Algorithm " << algorithm << " unknown" << std::endl;
    return 1;
  }

  unsigned int qgrams = 0;
  bool rawnumbers = true;
  if (vm.count("qgram") || vm.count("whitespace")) {
    rawnumbers = false;

    if (vm.count("qgram")) {
      qgrams = vm["qgram"].as<unsigned int>();
    }
  }

  std::string inputfile = vm["input"].as<std::string>();

  Timing timings;

  unsigned int preprocwindow = INT_MAX;
  if (vm.count("preprocwindow")) {
    preprocwindow = vm["preprocwindow"].as<unsigned int>();
  }

  std::cout << "Preprocessing Input ..." << std::endl;
  Timing::Interval* commonprepare = timings.create_enroll("commonprepare");
  commonprepare->start();
  Timing::Interval* dojoin = timings.create_enroll("dojoin");

  std::cout << "running algorithm " << algorithm << " with k = " << k << ", windowsize = " << windowsize << std::endl;
  // TODO: Refactor, there is reduncancy
  if (rawnumbers) {
    ParseToInt<add_original_int_records> parsetoint(*algo);
    // Fill the records DS with integer records that are prepared for the prefix filtering
    tokenize_whitespace tw;
    parsetoint.start<tokenize_whitespace>(inputfile, tw, 0);

    while (parsetoint.cont(tw, preprocwindow)) {
      commonprepare->stop();
      dojoin->start();
      algo->contjoin();
      dojoin->stop();
      commonprepare->start();
    }

  } else {
    ParseToInt<add_string_records> parsetoint(*algo);
    if (qgrams == 0) {
      tokenize_whitespace tw;
      parsetoint.start<tokenize_whitespace>(inputfile, tw, 0);
      while (parsetoint.cont(tw, preprocwindow)) {
        commonprepare->stop();
        dojoin->start();
        algo->contjoin();
        dojoin->stop();
        commonprepare->start();
      }
    } else {
      tokenize_qgram tq(qgrams);
      parsetoint.start<tokenize_qgram>(inputfile, tq, 0);
      while (parsetoint.cont(tq, preprocwindow)) {
        commonprepare->stop();
        dojoin->start();
        algo->contjoin();
        dojoin->stop();
        commonprepare->start();
      }
    }
  }
  commonprepare->stop();

  if (vm.count("statistics")) {
    std::cout << algo->statistics;
  }

  algo.reset();

  if (vm.count("timings")) {
    std::cout << "Timings:" << std::endl;
    std::cout << timings;
  }
  return 0;
}
