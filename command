A/
gcc prime_counter.c -o a.out && ./a.out 100000 4 static
./a.out 100000 4 dynamic
./a.out 100000 4 static bad

C/
g++ -O2 sobel_mt.cpp -pthread && ./a.out

D/
g++ mlfq.cpp && ./a.out

E/
g++ rt_sched.cpp && ./a.out rm
./a.out edf
./a.out rm overload


B/
g++ cursor_prison.cpp -o cursor_prison.exe
cursor_prison.exe Notepad


winget install -e --id BrechtSanders.WinLibs.POSIX.UCRT
g++ -O2 -municode cursor_prison.cpp -o cursor_prison.exe
