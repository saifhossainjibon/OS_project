/*
 * D. Multilevel Feedback Queue (MLFQ) with Aging  (Chapter 5: CPU scheduling)
 *
 * Compile: g++ mlfq.cpp -o mlfq
 * Run:     ./mlfq
 *
 * Q1 (highest): Round Robin, quantum 4 ms. Every new process starts here.
 * Q2 (middle) : Round Robin, quantum 8 ms. Gets processes that used a full Q1 quantum.
 * Q3 (lowest) : SRTF (shortest remaining time first). Gets processes that used a full Q2 quantum.
 * Aging       : a process waiting more than 25 ms in Q2 or Q3 moves UP one queue.
 *
 * The simulation moves 1 ms at a time (1 "tick").
 */
#include <cstdio>
#include <vector>
using namespace std;

const int Q1_QUANTUM = 4, Q2_QUANTUM = 8, AGING_LIMIT = 25;

struct Process {
    const char *name;
    int arrival, burst;     /* given */
    int left;               /* CPU time still needed */
    int level;              /* which queue now: 1, 2 or 3 */
    int used;               /* ms used in the current quantum */
    int wait;               /* ms spent waiting in Q2/Q3 (for aging) */
    int order;              /* who entered the queue first (gives Round Robin order) */
    int first_run, finish;
};

Process p[] = {
    {"P1",  0, 30}, {"P2",  2,  6}, {"P3",  4, 14}, {"P4",  6,  3},
    {"P5",  8, 40}, {"P6", 10,  9}, {"P7", 45,  5},
};
int n = sizeof(p) / sizeof(p[0]);
int ticket = 0;             /* counter used to remember the queue order */

/* put process i at the END of queue 'level' */
void enqueue(int i, int level) {
    p[i].level = level;
    p[i].used = 0;
    p[i].wait = 0;
    p[i].order = ticket++;
}

bool ready(int i, int t) { return p[i].arrival <= t && p[i].left > 0; }

/* is process a better choice than b ? (smaller level first, then queue rules) */
bool better(int a, int b) {
    if (p[a].level != p[b].level) return p[a].level < p[b].level;   /* higher-priority queue wins */
    if (p[a].level == 3 && p[a].left != p[b].left) return p[a].left < p[b].left;   /* Q3: SRTF */
    return p[a].order < p[b].order;                                  /* Q1/Q2: Round Robin = first come */
}

/* find the best ready process (ignoring 'skip', the one currently running) */
int pick(int t, int skip) {
    int best = -1;
    for (int i = 0; i < n; i++)
        if (i != skip && ready(i, t) && (best == -1 || better(i, best))) best = i;
    return best;
}

int main() {
    vector<int> gantt;                  /* which process ran in each ms (-1 = idle) */
    int t = 0, running = -1, finished = 0;

    for (int i = 0; i < n; i++) { p[i].left = p[i].burst; p[i].first_run = -1; }

    while (finished < n) {
        /* 1. new processes arrive in Q1 */
        for (int i = 0; i < n; i++) if (p[i].arrival == t) enqueue(i, 1);

        /* 2. look at the running process */
        if (running != -1) {
            Process &r = p[running];
            if (r.left == 0) {                                   /* finished */
                r.finish = t; finished++; running = -1;
            } else if (r.level == 1 && r.used == Q1_QUANTUM) {   /* used full quantum -> go down */
                printf("t=%3d: %s used its full quantum, Q1 -> Q2\n", t, r.name);
                enqueue(running, 2); running = -1;
            } else if (r.level == 2 && r.used == Q2_QUANTUM) {
                printf("t=%3d: %s used its full quantum, Q2 -> Q3\n", t, r.name);
                enqueue(running, 3); running = -1;
            } else {                                             /* preemption by a better process? */
                int b = pick(t, running);
                if (b != -1 && (p[b].level < r.level || (r.level == 3 && p[b].left < r.left))) {
                    printf("t=%3d: %s preempted by %s\n", t, r.name, p[b].name);
                    enqueue(running, r.level); running = -1;
                }
            }
        }
        if (finished == n) break;

        /* 3. CPU is free: choose the next process */
        if (running == -1) {
            running = pick(t, -1);
            if (running != -1) {
                p[running].wait = 0;
                if (p[running].first_run == -1) p[running].first_run = t;
            }
        }

        /* 4. run for 1 ms */
        gantt.push_back(running);
        if (running != -1) { p[running].left--; p[running].used++; }

        /* 5. aging: every ready process in Q2/Q3 waited 1 more ms */
        for (int i = 0; i < n; i++) {
            if (i == running || !ready(i, t) || p[i].level == 1) continue;
            p[i].wait++;
            if (p[i].wait > AGING_LIMIT) {
                printf("t=%3d: AGING  %s waited more than %d ms, Q%d -> Q%d\n",
                       t + 1, p[i].name, AGING_LIMIT, p[i].level, p[i].level - 1);
                enqueue(i, p[i].level - 1);
            }
        }
        t++;
    }

    /* ----- Gantt chart: join equal neighbours into one block ----- */
    printf("\nGantt chart:\n");
    vector<int> who, from;
    for (int i = 0; i < (int)gantt.size(); i++)
        if (i == 0 || gantt[i] != gantt[i - 1]) { who.push_back(gantt[i]); from.push_back(i); }
    for (int k = 0; k < (int)who.size(); k++) printf("|  %-4s ", who[k] == -1 ? "idle" : p[who[k]].name);
    printf("|\n");
    for (int k = 0; k < (int)who.size(); k++) printf("%-8d", from[k]);
    printf("%d\n", (int)gantt.size());

    /* ----- result table ----- */
    printf("\nProcess  Arrival  Burst  Finish  Turnaround  Waiting  Response\n");
    double sw = 0, st = 0, sr = 0;
    for (int i = 0; i < n; i++) {
        int tat  = p[i].finish - p[i].arrival;          /* turnaround = finish - arrival */
        int wt   = tat - p[i].burst;                    /* waiting    = turnaround - burst */
        int resp = p[i].first_run - p[i].arrival;       /* response   = first run - arrival */
        printf("%-8s %-8d %-6d %-7d %-11d %-8d %d\n", p[i].name, p[i].arrival, p[i].burst, p[i].finish, tat, wt, resp);
        st += tat; sw += wt; sr += resp;
    }
    printf("Average turnaround = %.2f, waiting = %.2f, response = %.2f\n", st / n, sw / n, sr / n);
    return 0;
}
