The levelling of ctl.snake_level (src/vr_snake_view.cpp), tested on the shipped file with stub headers.
Run from this folder:
  clang++ -std=c++17 -O1 -I inc -I . -I ../../src test.cpp stub.cpp ../../src/vr_snake_view.cpp -o t.exe && ./t.exe
Expect 24 PASS lines, three sweep lines with steps under 1 degree, FAILS=0 (2026-11-28).
