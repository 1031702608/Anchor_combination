CXX ?= g++
CXXFLAGS ?= -O3 -std=c++17 -fopenmp -pthread
TARGET := icss_v5_independent
ROOT_DIR := $(abspath ../..)
RESULT_DIR := $(ROOT_DIR)/results/icss_v5_independent/smoke
SOURCES := main.cpp
HEADERS := AdaptiveActionSelector.h AdaptivePortfolioOptimizer.h \
	CanonicalSuffixActionSelector.h Component.h \
	CriticalTriangleGateScorer.h EndogenousCardinalityPlanner.h Graph.h \
	HGCombinationEffectTest.h IncumbentResidualActionGenerator.h \
	IndependentAnchorPipeline.h IndependentMarginalActionMiner.h \
	IndependentPortfolioConstructor.h ResidualSynergyIndex.h \
	SynergyAwareSelector.h TrussGainEvaluator.h algorithms.h

.PHONY: all smoke clean

all: $(TARGET)

$(TARGET): $(SOURCES) $(HEADERS)
	$(CXX) $(CXXFLAGS) $(SOURCES) -o $@

smoke: $(TARGET)
	mkdir -p $(RESULT_DIR)
	/usr/bin/time -f 'elapsed_seconds %e\nmax_rss_kb %M' \
		-o $(RESULT_DIR)/timing.txt \
		./$(TARGET) testdata/sub1_facebook.txt 2 1 1 \
		$(RESULT_DIR)/report.txt full 0.2 \
		>$(RESULT_DIR)/run.log 2>&1
	grep -q 'calls_pgas_right 0' $(RESULT_DIR)/report.txt
	grep -q '^independent_anchors [0-9]' $(RESULT_DIR)/report.txt
	grep -q '\[icss\] gain=' $(RESULT_DIR)/run.log

clean:
	$(RM) $(TARGET)
