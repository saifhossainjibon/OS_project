/*
 * E. Real-Time Scheduler: Rate Monotonic (RM) / Earliest Deadline First (EDF) + Polling Server
 * (Chapter 5: real-time CPU scheduling)
 *
 * Compile: g++ rt_sched.cpp -o rt_sched
 * Run:     ./rt_sched rm              (Rate Monotonic)
 *          ./rt_sched edf             (Earliest Deadline First)
 *          ./rt_sched rm overload     (task set that is too heavy -> deadline misses)
 *          ./rt_sched rm demo         (RM misses a deadline, EDF does not: ./rt_sched edf demo)
 *          ./rt_sched rm normal 7     (last number = random seed for the aperiodic jobs)
 *
 * Every task has: C = run time per period, T = period. Deadline = end of its period.
 * The Polling Server is also a periodic task (Ts = 10, Cs = 2). It runs aperiodic jobs.
 * Time moves 1 unit at a time over one hyper-period (LCM of all periods).
 */
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <cstring>
using namespace std;

struct Task { const char *name; int C, T; int left, deadline; };
struct Aperiodic { int arrival, exec, left; };

int gcd(int a, int b) { return b == 0 ? a : gcd(b, a % b); }

int main(int argc, char *argv[]) {
    bool edf = (argc > 1 && strcmp(argv[1], "edf") == 0);
    const char *set = (argc > 2) ? argv[2] : "normal";
    unsigned seed = (argc > 3) ? atoi(argv[3]) : 1;

    /* periodic tasks; the LAST one (index n-1) is the polling server */
    Task normal[]  = { {"T1", 1, 4}, {"T2", 2, 8}, {"T3", 2, 20}, {"PS", 2, 10} };
    Task heavy[]   = { {"T1", 2, 4}, {"T2", 3, 6}, {"T3", 2, 12}, {"PS", 2, 10} };
    Task demo[]    = { {"T1", 3, 6}, {"T2", 3, 15}, {"T3", 1, 30}, {"PS", 2, 10} };   /* U=0.93: EDF ok, RM can miss */
    Task *tasks = !strcmp(set, "overload") ? heavy : !strcmp(set, "demo") ? demo : normal;
    int n = 4, server = 3;
    for (int i = 0; i < n; i++) { tasks[i].left = 0; tasks[i].deadline = 0; }

    /* ----- schedulability test ----- */
    double U = 0; int H = 1;
    for (int i = 0; i < n; i++) { U += (double)tasks[i].C / tasks[i].T; H = H / gcd(H, tasks[i].T) * tasks[i].T; }
    double bound = n * (pow(2.0, 1.0 / n) - 1);
    printf("CPU utilisation U = sum(C/T) = %.3f\n", U);
    printf("RM  bound n(2^(1/n)-1) = %.3f -> %s\n", bound, U <= bound ? "U <= bound: SCHEDULABLE" : "U > bound: not guaranteed (simulation will show)");
    printf("EDF bound U <= 1.0     -> %s\n", U <= 1.0 ? "SCHEDULABLE" : "NOT schedulable");
    printf("Hyper-period = %d\n\n", H);

    /* ----- random aperiodic jobs (they arrive at random times) ----- */
    srand(seed);
    Aperiodic job[5];
    printf("Aperiodic jobs:");
    for (int i = 0; i < 5; i++) {
        job[i].arrival = rand() % (H * 2 / 3);
        job[i].exec = 1 + rand() % 3;
        job[i].left = job[i].exec;
        printf("  A%d(arrive %d, needs %d)", i + 1, job[i].arrival, job[i].exec);
    }
    printf("\n\n--- %s ---\n", edf ? "EDF" : "Rate Monotonic");

    int last = -2;                                  /* who ran in the previous unit (-1 = idle) */
    int switches = 0, misses = 0;
    char timeline[5][200];                          /* one row per task + idle, for printing */
    memset(timeline, '.', sizeof timeline);

    for (int t = 0; t <= H; t++) {
        /* 1. deadline check: a job still not finished when its deadline arrives = MISS */
        for (int i = 0; i < n; i++)
            if (i != server && tasks[i].left > 0 && t >= tasks[i].deadline) {
                printf("t=%3d: *** DEADLINE MISS: %s (deadline was %d)\n", t, tasks[i].name, tasks[i].deadline);
                misses++; tasks[i].left = 0;
            }
        if (t == H) break;

        /* 2. new period starts: release a new job (server gets a new budget) */
        for (int i = 0; i < n; i++)
            if (t % tasks[i].T == 0) {
                tasks[i].left = tasks[i].C;
                tasks[i].deadline = t + tasks[i].T;
                if (i == server) printf("t=%3d: polling server gets new budget %d\n", t, tasks[i].C);
            }
        for (int i = 0; i < 5; i++)
            if (job[i].arrival == t) printf("t=%3d: aperiodic job A%d arrives\n", t, i + 1);

        /* 3. find the oldest aperiodic job that is waiting */
        int waiting = -1;
        for (int i = 0; i < 5; i++)
            if (job[i].arrival <= t && job[i].left > 0 && (waiting == -1 || job[i].arrival < job[waiting].arrival)) waiting = i;

        /* 4. choose the highest-priority ready task */
        int run;
        while (true) {
            run = -1;
            for (int i = 0; i < n; i++) {
                if (tasks[i].left == 0) continue;
                /* RM: smaller period wins.  EDF: earlier absolute deadline wins. */
                int key  = edf ? tasks[i].deadline : tasks[i].T;
                int best = (run == -1) ? 0 : (edf ? tasks[run].deadline : tasks[run].T);
                if (run == -1 || key < best) run = i;
            }
            if (run == server && waiting == -1) {          /* server chosen but nothing to serve */
                printf("t=%3d: polling server has no aperiodic job -> gives up its budget\n", t);
                tasks[server].left = 0;
                continue;                                  /* choose again */
            }
            break;
        }

        /* 5. context switch? */
        if (run != last) {
            printf("t=%3d: context switch -> %s\n", t, run == -1 ? "IDLE" : tasks[run].name);
            if (run == server) printf("t=%3d: polling server invoked\n", t);
            switches++; last = run;
        }

        /* 6. run for one time unit */
        timeline[run == -1 ? 4 : run][t] = '#';
        if (run != -1) {
            tasks[run].left--;
            if (run == server) {
                job[waiting].left--;
                if (job[waiting].left == 0) printf("t=%3d: aperiodic job A%d finished\n", t + 1, waiting + 1);
            }
        }
    }

    printf("\nTimeline (# = running):\n");
    for (int i = 0; i < 5; i++) {
        printf("%-5s ", i == 4 ? "IDLE" : tasks[i].name);
        for (int t = 0; t < H; t++) putchar(timeline[i][t]);
        putchar('\n');
    }
    printf("\nContext switches = %d, deadline misses = %d\n", switches, misses);
    return 0;
}
