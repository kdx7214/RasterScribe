CXX ?= g++
CXXFLAGS ?= -O2 -Wall -Wextra -std=c++17
FFMPEG_CFLAGS := $(shell pkg-config --cflags libavformat libavcodec libavutil)
FFMPEG_LIBS := $(shell pkg-config --libs libavformat libavcodec libavutil)

rsdecode: rsdecode.cpp
	$(CXX) $(CPPFLAGS) $(FFMPEG_CFLAGS) $(CXXFLAGS) $(LDFLAGS) -o $@ $< $(FFMPEG_LIBS) $(LDLIBS)

.PHONY: clean
clean:
	$(RM) rsdecode
