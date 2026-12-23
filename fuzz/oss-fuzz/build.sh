#!/bin/bash -eu
# Template for google/oss-fuzz. Builds both harnesses with the flags OSS-Fuzz
# supplies ($CC, $CFLAGS, $LIB_FUZZING_ENGINE) and packages the seed corpus.
for harness in fuzz_strictnum fuzz_extended; do
  $CC $CFLAGS -std=c99 -I. tests/$harness.c $LIB_FUZZING_ENGINE -o $OUT/$harness
  zip -q -j $OUT/${harness}_seed_corpus.zip tests/fuzz_corpus/*
done
