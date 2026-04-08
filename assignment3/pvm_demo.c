/*
 * pvm_demo.c — Parallel Matrix Multiplication using PVM 3.4.6
 *
 * Computes C = A * B for N×N matrices.
 *
 * A and B are filled deterministically using SEED so every run produces
 * identical inputs.  After computation the master writes three files:
 *
 *   output/matrix_a.txt   — input matrix A (fixed)
 *   output/matrix_b.txt   — input matrix B (fixed)
 *   output/matrix_c.txt   — result matrix C = A * B
 *
 * Algorithm (row-block decomposition):
 *   The master splits the rows of A into equal chunks and broadcasts the
 *   full matrix B to every worker.  Each worker independently computes
 *   its rows of C and sends them back.  The master assembles C and
 *   verifies it against a sequential reference result.
 *
 * Role detection: pvm_parent() == PvmNoParent → master, else → worker.
 *
 * Compile:
 *   gcc pvm_demo.c -o pvm_demo \
 *       -I$PVM_ROOT/include \
 *       -L$PVM_ROOT/lib/$PVM_ARCH -lpvm3 -lm
 *
 * Install (PVM searches this path for spawn targets):
 *   cp pvm_demo $PVM_ROOT/bin/$PVM_ARCH/
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <sys/stat.h>
#include "pvm3.h"

/* ── tunables ─────────────────────────────────────────────────────── */
#define N           4096          /* matrix dimension (N×N)              */
#define NWORKERS      4          /* parallel worker tasks to spawn      */
#define SEED         42          /* fixed seed → reproducible A and B   */
#define OUTPUT_DIR  "/workspace/output"
#define CORNER        5          /* print top-left CORNER×CORNER of C   */

/* ── message tags ─────────────────────────────────────────────────── */
#define TAG_WORK   1             /* master → worker                     */
#define TAG_RESULT 2             /* worker → master                     */

/* ================================================================== */
/*  Utility functions                                                  */
/* ================================================================== */

static double wall_time(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec * 1e-9;
}

/* Fill an n×n matrix deterministically using the global rand() state */
static void mat_fill(double *M, int n)
{
    for (int i = 0; i < n * n; i++)
        M[i] = rand() / (double)RAND_MAX;
}

/* Sequential C = A * B  (row-major, n×n, for reference / verification) */
static void mat_mul_seq(const double *A, const double *B,
                        double *C, int n)
{
    memset(C, 0, sizeof(double) * n * n);
    for (int i = 0; i < n; i++)
        for (int k = 0; k < n; k++) {
            double aik = A[i * n + k];
            for (int j = 0; j < n; j++)
                C[i * n + j] += aik * B[k * n + j];
        }
}

/* Maximum absolute element-wise difference */
static double mat_max_diff(const double *X, const double *Y, int n)
{
    double d = 0.0;
    for (int i = 0; i < n * n; i++) {
        double v = fabs(X[i] - Y[i]);
        if (v > d) d = v;
    }
    return d;
}

/*
 * Write an n×n matrix to a text file.
 * Format:
 *   # <label> (<n> x <n>), seed=SEED
 *   <n> <n>
 *   <row 0: n space-separated doubles>
 *   <row 1>
 *   ...
 */
static void write_matrix(const char *path, const char *label,
                         const double *M, int n)
{
    FILE *f = fopen(path, "w");
    if (!f) { perror(path); return; }

    fprintf(f, "# %s (%d x %d), seed=%d\n", label, n, n, SEED);
    fprintf(f, "%d %d\n", n, n);
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
            fprintf(f, "%.8f", M[i * n + j]);
            if (j < n - 1) fputc(' ', f);
        }
        fputc('\n', f);
    }
    fclose(f);
    printf("[master] wrote %s\n", path);
}

/* Print the top-left corner of a matrix to stdout */
static void print_corner(const char *label, const double *M, int n, int c)
{
    if (c > n) c = n;
    printf("\n  %s  (top-left %d×%d corner)\n", label, c, c);
    for (int i = 0; i < c; i++) {
        printf("  ");
        for (int j = 0; j < c; j++)
            printf("%12.4f", M[i * n + j]);
        printf("\n");
    }
}

/* ================================================================== */
/*  Worker                                                            */
/* ================================================================== */
static void run_worker(void)
{
    int parent = pvm_parent();
    int mytid  = pvm_mytid();

    /* receive work packet */
    pvm_recv(parent, TAG_WORK);

    int row_start, row_count;
    pvm_upkint(&row_start, 1, 1);
    pvm_upkint(&row_count, 1, 1);

    double *A_chunk = malloc(sizeof(double) * row_count * N);
    double *B       = malloc(sizeof(double) * N * N);
    if (!A_chunk || !B) { pvm_exit(); exit(1); }

    pvm_upkdouble(A_chunk, row_count * N, 1);
    pvm_upkdouble(B,       N * N,         1);

    printf("[worker tid=%d] rows %d–%d received\n",
           mytid, row_start, row_start + row_count - 1);
    fflush(stdout);

    /* compute C_chunk = A_chunk * B */
    double *C_chunk = calloc(row_count * N, sizeof(double));
    if (!C_chunk) { pvm_exit(); exit(1); }

    for (int i = 0; i < row_count; i++)
        for (int k = 0; k < N; k++) {
            double aik = A_chunk[i * N + k];
            for (int j = 0; j < N; j++)
                C_chunk[i * N + j] += aik * B[k * N + j];
        }

    printf("[worker tid=%d] rows %d–%d done\n",
           mytid, row_start, row_start + row_count - 1);
    fflush(stdout);

    /* send result back */
    pvm_initsend(PvmDataDefault);
    pvm_pkint(&row_start,  1, 1);
    pvm_pkint(&row_count,  1, 1);
    pvm_pkdouble(C_chunk, row_count * N, 1);
    pvm_send(parent, TAG_RESULT);

    free(A_chunk); free(B); free(C_chunk);
}

/* ================================================================== */
/*  Master                                                            */
/* ================================================================== */
static void run_master(void)
{
    /* reproducible matrices: same seed → same A and B every run */
    srand(SEED);

    printf("[master] tid        = %d\n", pvm_mytid());
    printf("[master] matrix     = %d × %d\n", N, N);
    printf("[master] seed       = %d  (reproducible inputs)\n", SEED);
    printf("[master] workers    = %d\n", NWORKERS);
    fflush(stdout);

    /* ── allocate matrices ───────────────────────────────────────── */
    double *A     = malloc(sizeof(double) * N * N);
    double *B     = malloc(sizeof(double) * N * N);
    double *C_par = malloc(sizeof(double) * N * N);
    double *C_seq = malloc(sizeof(double) * N * N);
    if (!A || !B || !C_par || !C_seq) {
        fprintf(stderr, "[master] malloc failed\n");
        pvm_exit(); exit(1);
    }

    mat_fill(A, N);
    mat_fill(B, N);

    /* ── write fixed inputs to disk ──────────────────────────────── */
    mkdir(OUTPUT_DIR, 0755);
    write_matrix(OUTPUT_DIR "/matrix_a.txt", "Matrix A", A, N);
    write_matrix(OUTPUT_DIR "/matrix_b.txt", "Matrix B", B, N);

    /* ── spawn workers ───────────────────────────────────────────── */
    int tids[NWORKERS];
    int spawned = pvm_spawn("pvm_demo", (char **)NULL,
                            PvmTaskDefault, (char *)NULL,
                            NWORKERS, tids);
    if (spawned <= 0) {
        fprintf(stderr,
                "[master] pvm_spawn failed (code %d).\n"
                "         Is pvmd running? Is pvm_demo in "
                "$PVM_ROOT/bin/$PVM_ARCH/ ?\n", spawned);
        pvm_exit(); exit(1);
    }
    printf("[master] spawned %d worker(s)\n", spawned);

    /* ── distribute work (row-block decomposition) ───────────────── */
    double t_start = wall_time();

    int base   = N / spawned;
    int extra  = N % spawned;
    int offset = 0;

    for (int i = 0; i < spawned; i++) {
        int row_count = base + (i < extra ? 1 : 0);
        int row_start = offset;
        offset += row_count;

        pvm_initsend(PvmDataDefault);
        pvm_pkint(&row_start,  1, 1);
        pvm_pkint(&row_count,  1, 1);
        pvm_pkdouble(A + row_start * N, row_count * N, 1);
        pvm_pkdouble(B, N * N, 1);
        pvm_send(tids[i], TAG_WORK);

        printf("[master] sent rows %3d–%3d to worker %d (tid=%d)\n",
               row_start, row_start + row_count - 1, i, tids[i]);
    }

    /* ── collect results ─────────────────────────────────────────── */
    for (int i = 0; i < spawned; i++) {
        int row_start, row_count;
        pvm_recv(-1, TAG_RESULT);
        pvm_upkint(&row_start, 1, 1);
        pvm_upkint(&row_count, 1, 1);
        pvm_upkdouble(C_par + row_start * N, row_count * N, 1);
        printf("[master] received rows %3d–%3d\n",
               row_start, row_start + row_count - 1);
    }

    double t_par = wall_time() - t_start;

    /* ── sequential reference ────────────────────────────────────── */
    double t_seq_start = wall_time();
    mat_mul_seq(A, B, C_seq, N);
    double t_seq = wall_time() - t_seq_start;

    /* ── verify ──────────────────────────────────────────────────── */
    double err = mat_max_diff(C_par, C_seq, N);

    /* ── write result matrix ─────────────────────────────────────── */
    write_matrix(OUTPUT_DIR "/matrix_c.txt", "Matrix C = A*B", C_par, N);

    /* ── report ──────────────────────────────────────────────────── */
    printf("\n=========================================\n");
    printf("  Parallel Matrix Multiplication — Results\n");
    printf("=========================================\n");
    printf("  Matrix size      : %d × %d\n",    N, N);
    printf("  Workers          : %d\n",          spawned);
    printf("  Seed             : %d\n",          SEED);
    printf("  Parallel time    : %.4f s\n",      t_par);
    printf("  Sequential time  : %.4f s\n",      t_seq);
    printf("  Speedup          : %.2f×\n",       t_seq / t_par);
    printf("  Max abs error    : %.2e\n",        err);
    printf("  Correctness      : %s\n",
           err < 1e-6 ? "PASS" : "FAIL");
    printf("=========================================\n");
    printf("  Output files in  : %s/\n", OUTPUT_DIR);
    printf("=========================================\n");

    print_corner("C (parallel result)", C_par, N, CORNER);

    free(A); free(B); free(C_par); free(C_seq);
}

/* ================================================================== */
int main(void)
{
    if (pvm_parent() == PvmNoParent)
        run_master();
    else
        run_worker();

    pvm_exit();
    return 0;
}
