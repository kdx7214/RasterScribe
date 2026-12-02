CXX ?= g++
CXXFLAGS ?= -O2 -Wall -Wextra -std=c++17
FFMPEG_CFLAGS := $(shell pkg-config --cflags libavformat libavcodec libavutil)
FFMPEG_LIBS := $(shell pkg-config --libs libavformat libavcodec libavutil)

rsdecode: rsdecode.cpp
	$(CXX) $(CPPFLAGS) $(FFMPEG_CFLAGS) $(CXXFLAGS) $(LDFLAGS) -o $@ $< $(FFMPEG_LIBS) $(LDLIBS)

rsgen: rsgen.cpp rsglyph.h
	$(CXX) $(CPPFLAGS) $(shell pkg-config --cflags freetype2 fontconfig) $(CXXFLAGS) $(LDFLAGS) -o $@ $< $(shell pkg-config --libs freetype2 fontconfig) $(LDLIBS)

LIBTORCH_DIR ?= $(HOME)/libraries/libtorch
TORCH_CFLAGS = -isystem $(LIBTORCH_DIR)/include -isystem $(LIBTORCH_DIR)/include/torch/csrc/api/include -D_GLIBCXX_USE_CXX11_ABI=1
TORCH_LIBS = -L$(LIBTORCH_DIR)/lib -Wl,-rpath,$(LIBTORCH_DIR)/lib -ltorch -ltorch_cpu -lc10

rstorch_test: rstorch_test.cpp
	$(CXX) $(CPPFLAGS) $(TORCH_CFLAGS) $(CXXFLAGS) $(LDFLAGS) -o $@ $< $(TORCH_LIBS) $(LDLIBS)

rsglyph_test: rsglyph_test.cpp rsglyph.h
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(LDFLAGS) -o $@ $< $(LDLIBS)

rstrain_smoke: rstrain_smoke.cpp rsglyph.h
	$(CXX) $(CPPFLAGS) $(TORCH_CFLAGS) $(CXXFLAGS) $(LDFLAGS) -o $@ $< $(TORCH_LIBS) $(LDLIBS)

rsfontdiag: rsfontdiag.cpp rsglyph.h
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(LDFLAGS) -o $@ $< $(LDLIBS)

rsdiag: rsdiag.cpp rsglyph.h rsnormalize.h
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(LDFLAGS) -o $@ $< $(LDLIBS)

rstrain: rstrain.cpp rsglyph.h rsnormalize.h rsnet.h
	$(CXX) $(CPPFLAGS) $(TORCH_CFLAGS) $(CXXFLAGS) $(LDFLAGS) -o $@ $< $(TORCH_LIBS) $(LDLIBS)

rsrecognize: rsrecognize.cpp rsnet.h rsglyph.h rsnormalize.h
	$(CXX) $(CPPFLAGS) $(TORCH_CFLAGS) $(CXXFLAGS) $(LDFLAGS) -o $@ $< $(TORCH_LIBS) $(LDLIBS)

rsreview: rsreview.cpp rsglyph.h
	$(CXX) $(CPPFLAGS) $(shell pkg-config --cflags Qt6Widgets) $(CXXFLAGS) -fPIC $(LDFLAGS) -o $@ $< $(shell pkg-config --libs Qt6Widgets) $(LDLIBS)

rsalign: rsalign.cpp
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(LDFLAGS) -o $@ $< $(LDLIBS)

.PHONY: clean
clean:
	$(RM) rsdecode rsgen rstorch_test rsglyph_test rstrain_smoke rstrain rsdiag rsrecognize rsfontdiag rsreview rsalign
