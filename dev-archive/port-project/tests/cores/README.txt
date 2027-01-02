Which thread may use which cores (src/vr_cores_logic.h; DRK-099 / F-758, switches DRK-115 to DRK-118, 2027-01-02). No game, no SDK.
Run from this folder:
  clang++ -std=c++17 -O2 test.cpp -o t.exe && ./t.exe
Expect every line PASS and FAILS=0. It checks the rule for each processor shape (a 14600K, 4 cores, 6 and 8 cores of one kind,
8 cores without second threads, 8 fast + 8 small, 2 fast + 8 small), the sorting by load and what each switch asks for.
