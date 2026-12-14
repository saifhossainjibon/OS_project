/*
 * A. Parallel Prime Number Counter  (Chapter 3: processes, fork, pipes)
 *
 * Compile: gcc prime_counter.c -o prime_counter
 * Run:     ./prime_counter 100000 4 static        (equal split)
 *          ./prime_counter 100000 4 dynamic       (load balancing, 500 numbers at a time)
 *          ./prime_counter 100000 4 static bad    (test the error case)
 *
 * Idea:
 *   - Parent creates W child processes with fork().
 *   - Parent sends each child a range {start, end} through a pipe.
 *   - Child counts the primes in that range and sends the count back through another pipe.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/select.h>
#include <sys/wait.h>

#define MAX_W 32         /* Maximum number of worker processes allowed is 32 */
#define BATCH 500        /* how many numbers one task has in dynamic mode */
#define STOP  -999       /* special message: "no more work, please exit" */

typedef struct { long start, end; } Range;

int  to_child[MAX_W][2];     /* pipe: parent -> child (sends the range) */
int  from_child[MAX_W][2];   /* pipe: child -> parent (sends the count) */
long N;                      /* upper limit */
long next_number = 0;        /* dynamic mode: first number not given to anybody yet */

/* check one number (trial division) */
int is_prime(long n) {
    if (n < 2) return 0;
    for (long d = 2; d * d <= n; d++)
        if (n % d == 0) return 0;
    return 1;
}

/* ---------- code that runs INSIDE the child process ---------- */
void child_work(int i) {
    close(to_child[i][1]);      /* child only reads from this pipe  */
    close(from_child[i][0]);    /* child only writes to this pipe   */
    Range r;
    while (read(to_child[i][0], &r, sizeof r) == sizeof r) {   /* wait for work */
        if (r.start == STOP) break;                            /* parent says: finish */
        long count;
        if (r.start > r.end || r.start < 0) {
            count = -1;                                        /* bad range -> report error */
        } else {
            count = 0;
            for (long n = r.start; n <= r.end; n++) count += is_prime(n);
        }
        if (write(from_child[i][1], &count, sizeof count) < 0) break;   /* send answer */
    }
    exit(0);
}

/* ---------- small helpers for the parent ---------- */
void send_range(int i, long start, long end) {
    Range r = { start, end };
    if (write(to_child[i][1], &r, sizeof r) < 0) perror("write");
}

long get_result(int i) {
    long count = 0;
    if (read(from_child[i][0], &count, sizeof count) <= 0) perror("read");
    return count;
}

/* dynamic mode: give worker i the next small batch */
void give_batch(int i) {
    long s = next_number;
    long e = s + BATCH - 1;
    if (e > N) e = N;
    next_number = e + 1;
    send_range(i, s, e);
}

int main(int argc, char *argv[]) {
    if (argc < 4) { printf("usage: %s N W static|dynamic [bad]\n", argv[0]); return 1; }
    N = atol(argv[1]);
    int W = atoi(argv[2]);
    int dynamic = (strcmp(argv[3], "dynamic") == 0);
    int bad = (argc > 4);                       /* send a wrong range to worker 0 */
    if (W < 1 || W > MAX_W) { printf("W must be 1..%d\n", MAX_W); return 1; }

    /* 1. create the pipes and the child processes */
    for (int i = 0; i < W; i++) {
        pipe(to_child[i]);
        pipe(from_child[i]);
        if (fork() == 0) child_work(i);         /* fork() returns 0 only inside the child */
        close(to_child[i][0]);                  /* parent only writes to this pipe */
        close(from_child[i][1]);                /* parent only reads from this pipe */
    }

    long total = 0;
    int error = 0;

    if (!dynamic) {
        /* 2a. STATIC: cut [0, N] into W equal parts, one per child */
        long part = (N + 1) / W;
        for (int i = 0; i < W; i++) {
            long s = i * part;
            long e = (i == W - 1) ? N : s + part - 1;
            if (bad && i == 0) send_range(i, e, s);      /* start > end : invalid */
            else               send_range(i, s, e);
        }
        for (int i = 0; i < W; i++) {
            long c = get_result(i);
            if (c < 0) { printf("ERROR: worker %d got an invalid range\n", i); error = 1; }
            else { printf("worker %d found %ld primes\n", i, c); total += c; }
        }
        for (int i = 0; i < W; i++) send_range(i, STOP, STOP);
    } else {
        /* 2b. DYNAMIC: master-worker. Give every worker one small batch first.
           Then whoever finishes first gets the next batch, until N is finished. */
        int busy[MAX_W] = {0}, active = 0, batches[MAX_W] = {0};
        for (int i = 0; i < W && next_number <= N; i++) {
            if (bad && i == 0) { send_range(i, 10, 5); next_number += BATCH; }  /* invalid task */
            else give_batch(i);
            busy[i] = 1; active++;
        }
        while (active > 0) {
            /* select() sleeps until at least one child has written its answer */
            fd_set set; FD_ZERO(&set); int maxfd = 0;
            for (int i = 0; i < W; i++)
                if (busy[i]) { FD_SET(from_child[i][0], &set); if (from_child[i][0] > maxfd) maxfd = from_child[i][0]; }
            select(maxfd + 1, &set, NULL, NULL, NULL);

            for (int i = 0; i < W; i++) {
                if (!busy[i] || !FD_ISSET(from_child[i][0], &set)) continue;   /* i is not finished yet */
                long c = get_result(i);
                if (c < 0) { printf("ERROR: worker %d got an invalid range\n", i); error = 1; }
                else total += c;
                batches[i]++;
                if (next_number <= N) give_batch(i);         /* still work left: give more */
                else { send_range(i, STOP, STOP); busy[i] = 0; active--; }
            }
        }
        for (int i = 0; i < W; i++) printf("worker %d did %d batches\n", i, batches[i]);
    }

    for (int i = 0; i < W; i++) wait(NULL);     /* wait for children so they do not become zombies */
    if (error) printf("Result NOT reliable (error happened). Partial total = %ld\n", total);
    else       printf("Total primes up to %ld = %ld\n", N, total);
    return 0;
}
