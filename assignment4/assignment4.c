#include <stdio.h>
#include <stdlib.h>
#include <math.h>

typedef struct {
    int *members;
    int size;
} RequestSet;

void print_set(RequestSet *set){
    printf("{");
    for (int i = 0; i < set->size; i++){
        printf((i!=set->size-1) ? "%d, " : "%d}\n", set->members[i]);
    }
}

int build_request_sets(int N, RequestSet **out_sets, int *out_K)
{
    int K = (int)ceil(sqrt((double)N));
    if (K * K < N) K++;
    *out_K = K;

    *out_sets = (RequestSet *)malloc(N * sizeof(RequestSet));
    if (*out_sets == NULL) {
        fprintf(stderr, "Memory allocation failed for sets\n");
        return 0;
    }

    for (int i = 0; i < N; i++) {
        int row = i / K;
        int col = i % K;

        (*out_sets)[i].members = (int *)malloc((2 * K) * sizeof(int));
        if ((*out_sets)[i].members == NULL) {
            fprintf(stderr, "Memory allocation failed for set %d\n", i);

            for (int j = 0; j < i; j++)
                free((*out_sets)[j].members);
            free(*out_sets);
            return 0;
        }

        int cnt = 0;

        for (int c = 0; c < K; c++) {
            int node = row * K + c;
            if (node < N)
                (*out_sets)[i].members[cnt++] = node;
        }

        for (int r = 0; r < K; r++) {
            int node = r * K + col;
            if (node < N && r != row)
                (*out_sets)[i].members[cnt++] = node;
        }

        (*out_sets)[i].size = cnt;
        
        RequestSet set = (*out_sets)[i];
        printf("S[%d] | size=%d | degenerated=%d : ", i, set.size, set.size != 2*K-1);
        print_set(&set); 
    }

    return 1;
}

int main(void)
{
    int N;

    printf("Enter N: ");
    if (scanf("%d", &N) != 1) {
        fprintf(stderr, "Invalid input\n");
        return 1;
    }

    if (N < 1) {
        fprintf(stderr, "N must be positive\n");
        return 1;
    }

    RequestSet *sets = NULL;
    int K;

    if (!build_request_sets(N, &sets, &K)) {
        return 1;
    }

    for (int i = 0; i < N; i++)
        free(sets[i].members);
    free(sets);

    return 0;
}