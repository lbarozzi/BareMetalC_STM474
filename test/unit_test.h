/*
 * unit_test.h -- mini framework di test (header-only), sufficiente per il lab.
 *
 * A differenza di assert(), un controllo fallito NON ferma il programma:
 * viene stampato file:riga e si prosegue, cosi' si vedono tutti gli errori.
 * In un progetto reale: Unity / Ceedling (guida par. 35.3).
 */
#ifndef UNIT_TEST_H
#define UNIT_TEST_H

#include <stdio.h>

static int ut_failures;
static int ut_checks;

#define CHECK(cond)                                                        \
    do {                                                                   \
        ut_checks++;                                                       \
        if (!(cond)) {                                                     \
            ut_failures++;                                                 \
            printf("  FALLITO %s:%d  %s\n", __FILE__, __LINE__, #cond);    \
        }                                                                  \
    } while (0)

#define CHECK_EQ(expected, actual)                                         \
    do {                                                                   \
        long long ut_e = (long long)(expected), ut_a = (long long)(actual);\
        ut_checks++;                                                       \
        if (ut_e != ut_a) {                                                \
            ut_failures++;                                                 \
            printf("  FALLITO %s:%d  %s == %s  (atteso %lld, ottenuto %lld)\n", \
                   __FILE__, __LINE__, #expected, #actual, ut_e, ut_a);    \
        }                                                                  \
    } while (0)

#define RUN_TEST(fn)                                                       \
    do {                                                                   \
        int ut_before = ut_failures;                                       \
        fn();                                                              \
        printf("%s %s\n", (ut_failures == ut_before) ? "PASS" : "FAIL", #fn); \
    } while (0)

/* Da usare come ultima riga del main() dei test: exit code != 0 se qualcosa e' fallito */
#define TEST_SUMMARY()                                                     \
    (printf("\n%d controlli, %d falliti\n", ut_checks, ut_failures), ut_failures != 0)

#endif /* UNIT_TEST_H */
