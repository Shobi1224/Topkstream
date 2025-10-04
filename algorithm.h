#ifndef TOPKSTREAM_ALGORITHM_H
#define TOPKSTREAM_ALGORITHM_H

#include <fstream>

#include "data.h"
#include "statistics.h"
#include "timing.h"

class Algorithm {

	public:
		_Statistics statistics;

		virtual void addrecord(Record && record) = 0;

		double getwindowsize() { return windowsize; }
		double getcurrenttime() { return currenttime; }
		virtual void contjoin() = 0;
		
		void addpersettime(const double time) {
			persettimes << time << std::endl;
		}
		inline void persettimingstart() {
			if(timing) {
				persetinterval->start();
			}
		}
		inline void persettimingstop() {
			if(timing) {
				persetinterval->stop();
				addpersettime(persetinterval->getfloat());
				persetinterval->reset();
			}
		}
		std::ofstream persettimes;
	public:
		Algorithm(unsigned int k, double windowsize, const std::string & settimefile="") : persetinterval(nullptr), k(k), windowsize(windowsize) {
			if(settimefile != "") {
				timing = true;
				persettimes.open(settimefile);
				persettimes << std::setprecision(9);
				persetinterval = new Timing::Interval("persentinterval");
			} else {
				timing = false;
			}
		}
		virtual ~Algorithm() {
			persettimes.close();
		}
	protected:
		Timing::Interval * persetinterval;
		unsigned int k;
		double windowsize;
		double currenttime;
		bool timing;
};

template<class Algorithm>
struct ContJoin {
	using RecordQueue = typename Algorithm::RecordQueue;
	void operator()(Algorithm & algo, RecordQueue & records, unsigned long & removeditems, unsigned long & next_recordid) {
		// need to take snapshot because records gets smaller over time, but
		// recordid represents the numbering without record removal
		auto recordit = records.begin() + (next_recordid - removeditems);
		for(; recordit != records.end(); ++next_recordid) {
			// *recordit may become invalid during handlerecord, therefore it is
			// incremented after its evaluation, but before handlerecord is actually called
			algo.handlerecord(next_recordid, *(recordit++));
		}
	}
};

#endif
