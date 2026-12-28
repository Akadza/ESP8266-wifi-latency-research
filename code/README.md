# Research code

The published M73Core.h is the original cyclic-comparison helper. The host test exercises wraparound and equality; it is not proof of target integration. Build from the repository root with `c++ -std=c++11 tests/test_sequence.cpp -o sequence-test` and run `./sequence-test`. The full sanitized M79 source snapshot is prepared separately and has not yet been uploaded. No SDK binary is included. Do not patch an unverified target image.
