/*
 * C. Multi-threaded Sobel edge detection  (Chapter 4: threads, data parallelism)
 *
 * Compile: g++ -O2 sobel_mt.cpp -pthread -o sobel_mt
 * Run:     ./sobel_mt                 (test picture, 4 threads)
 *          ./sobel_mt 6               (test picture, 6 threads = T chosen by the user)
 *          ./sobel_mt 6 photo.pgm     (6 threads, your own grayscale .pgm picture)
 *
 * What it does:
 *   1. Makes (or loads) a grayscale picture = a 2D table of brightness numbers 0..255.
 *   2. Applies Sobel with T threads (you choose T) and saves  result.bmp  (ORIGINAL on the left, EDGES on the right).
 *   3. Runs the same work on a big picture with 1..8 threads and prints the speed-up.
 *
 * No mutex/lock is needed because:
 *   - the input picture is only READ by the threads
 *   - every thread WRITES only its own rows of the output
 */
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <thread>
#include <chrono>
using namespace std;
typedef unsigned char uchar;

/* Work done by ONE thread: apply Sobel to rows first..last */
void sobel_rows(const uchar *in, uchar *out, int W, int first, int last) {
    for (int y = first; y <= last; y++) {
        for (int x = 1; x < W - 1; x++) {
            const uchar *p = in + y * W + x;          /* p points to the centre pixel */
            /* Gx finds vertical edges (right side minus left side) */
            int gx = (p[-W+1] + 2*p[1] + p[W+1]) - (p[-W-1] + 2*p[-1] + p[W-1]);
            /* Gy finds horizontal edges (bottom minus top) */
            int gy = (p[W-1] + 2*p[W] + p[W+1]) - (p[-W-1] + 2*p[-W] + p[-W+1]);
            int v = abs(gx) + abs(gy);                /* edge strength */
            if (v > 255) v = 255;                     /* clamp to 0..255 */
            out[y * W + x] = v;
        }
    }
}

/* Cut the picture into T horizontal strips and give one strip to each thread */
void sobel_threads(const uchar *in, uchar *out, int W, int H, int T) {
    int rows = H - 2;                 /* rows 1..H-2 can be calculated (border has no full 3x3) */
    int per  = rows / T;              /* rows for each thread */
    vector<thread> workers;
    for (int t = 0; t < T; t++) {
        int first = 1 + t * per;
        int last  = first + per - 1;
        if (t == T - 1) last = H - 2;            /* last thread also takes the remainder rows */
        workers.emplace_back(sobel_rows, in, out, W, first, last);
    }
    for (auto &w : workers) w.join();            /* wait until all threads finish */
}

/* test picture: dark background + white rectangle + bright circle */
vector<uchar> make_picture(int W, int H) {
    vector<uchar> img(W * H, 50);
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            if (x > W/8 && x < W*3/8 && y > H/8 && y < H*3/8) img[y*W+x] = 200;      /* rectangle */
            int dx = x - W*3/4, dy = y - H*3/4, r = W/5;
            if (dx*dx + dy*dy < r*r) img[y*W+x] = 255;                               /* circle    */
        }
    return img;
}

/* read a binary PGM (P5) file */
bool load_pgm(const char *name, vector<uchar> &img, int &W, int &H) {
    FILE *f = fopen(name, "rb");
    if (!f) return false;
    int maxv;
    if (fscanf(f, "P5 %d %d %d", &W, &H, &maxv) != 3) { fclose(f); return false; }
    fgetc(f);
    img.resize(W * H);
    size_t got = fread(img.data(), 1, W * H, f);
    fclose(f);
    return got == (size_t)(W * H);
}

/* save "original | edges" side by side as a .bmp (opens in any picture viewer) */
void save_bmp(const char *name, const uchar *a, const uchar *b, int W, int H) {
    int outW = 2 * W, rowBytes = (outW * 3 + 3) / 4 * 4;
    int fileSize = 54 + rowBytes * H;
    uchar hdr[54] = {0};
    hdr[0] = 'B'; hdr[1] = 'M';
    int vals[][2] = {{2, fileSize}, {10, 54}, {14, 40}, {18, outW}, {22, H}, {34, rowBytes * H}};
    for (auto &v : vals) for (int k = 0; k < 4; k++) hdr[v[0] + k] = (v[1] >> (8 * k)) & 255;
    hdr[26] = 1; hdr[28] = 24;
    FILE *f = fopen(name, "wb");
    fwrite(hdr, 1, 54, f);
    vector<uchar> row(rowBytes);
    for (int y = H - 1; y >= 0; y--) {                    /* BMP stores rows bottom-to-top */
        for (int x = 0; x < outW; x++) {
            uchar g = (x < W) ? a[y * W + x] : b[y * W + x - W];
            row[x*3] = row[x*3+1] = row[x*3+2] = g;
        }
        fwrite(row.data(), 1, rowBytes, f);
    }
    fclose(f);
}

double seconds_for(const uchar *in, uchar *out, int W, int H, int T) {
    auto t0 = chrono::steady_clock::now();
    sobel_threads(in, out, W, H, T);
    return chrono::duration<double>(chrono::steady_clock::now() - t0).count();
}

int main(int argc, char *argv[]) {
    /* ---- part 1: show original and result ---- */
    int T = (argc > 1) ? atoi(argv[1]) : 4;          /* number of threads chosen by the user */
    vector<uchar> pic; int W = 512, H = 512;
    if (argc > 2) {
        if (!load_pgm(argv[2], pic, W, H)) { printf("cannot read %s (need binary P5 .pgm)\n", argv[2]); return 1; }
    } else pic = make_picture(W, H);
    if (T < 1 || T > H - 2) { printf("T must be between 1 and %d\n", H - 2); return 1; }
    vector<uchar> edges(W * H, 0);
    sobel_threads(pic.data(), edges.data(), W, H, T);
    save_bmp("result.bmp", pic.data(), edges.data(), W, H);
    printf("Picture %d x %d, %d thread(s). Saved result.bmp (left = original, right = edges)\n\n", H, W, T);

    /* ---- part 2: speed-up measurement on a big picture ---- */
    int BW = 4096, BH = 4096;
    vector<uchar> big = make_picture(BW, BH), bigOut(BW * BH, 0);
    double t1 = seconds_for(big.data(), bigOut.data(), BW, BH, 1);
    printf("Threads   Time(s)   Speed-up\n");
    for (int T = 1; T <= 8; T++) {
        double t = (T == 1) ? t1 : seconds_for(big.data(), bigOut.data(), BW, BH, T);
        printf("%4d     %.4f    %.2fx\n", T, t, t1 / t);
    }
    return 0;
}
