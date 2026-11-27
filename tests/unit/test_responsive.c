/* SPDX-License-Identifier: MIT */
#include "cui/cui_responsive.h"
#include <float.h>
#include <stdio.h>
#include <stdlib.h>
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x)) {                                                                                \
            fprintf(stderr, "%d: %s\n", __LINE__, #x);                                             \
            exit(1);                                                                               \
        }                                                                                          \
    } while (0)
static void test_columns(void) {
    const cui_responsive_column plan[] = {{220, 0}, {160, 2}, {80, 1}};
    float widths[] = {-1, -1, -1};
    CHECK(cui_responsive_columns(cui_responsive_query(900, NULL), plan, 3, 10, widths));
    CHECK(widths[0] == 220 && widths[1] == 440 && widths[2] == 220);
    CHECK(cui_responsive_columns(cui_responsive_query(480, NULL), plan, 3, 10, widths));
    CHECK(widths[0] == 220 && widths[1] == 160 && widths[2] == 80);
    CHECK(!cui_responsive_columns(cui_responsive_query(479, NULL), plan, 3, 10, widths));
    CHECK(widths[0] == 220 && widths[1] == 160 && widths[2] == 80);
    CHECK(!cui_responsive_columns(cui_responsive_query(900, NULL), plan, 3, FLT_MAX, widths));
    CHECK(!cui_responsive_columns(cui_responsive_query(NAN, NULL), plan, 3, 10, widths));
    CHECK(!cui_responsive_columns(cui_responsive_query(900, NULL), plan, 0, 0, widths));
    CHECK(!cui_responsive_columns(cui_responsive_query(900, NULL), plan, 3, NAN, widths));
    CHECK(!cui_responsive_columns(cui_responsive_query(900, NULL), plan, 3, 10, NULL));
    CHECK(!cui_responsive_columns(cui_responsive_query(900, NULL), NULL, 3, 10, widths));
    const cui_responsive_column invalid[] = {{220, 0}, {160, -1}};
    cui_responsive r = cui_responsive_query(1000, NULL);
    CHECK(!cui_responsive_columns(r, invalid, 2, 10, widths));
    CHECK(widths[0] == 220 && widths[1] == 160 && widths[2] == 80);
    const cui_responsive_column fixed[] = {{50, 0}, {65, 0}};
    CHECK(cui_responsive_columns(r, fixed, 2, 7, widths));
    CHECK(widths[0] == 50 && widths[1] == 65);
    const cui_responsive_column equal[] = {{0, FLT_MAX}, {0, FLT_MAX}};
    CHECK(cui_responsive_columns(r, equal, 2, 7, widths));
    CHECK(widths[0] == 496.5f && widths[1] == 496.5f);
    CHECK(cui_responsive_columns(cui_responsive_query(0, NULL), equal, 2, 0, widths));
    CHECK(widths[0] == 0 && widths[1] == 0);
}
int main(void) {
    test_columns();
    const float thresholds[] = {640, 768, 1024, 1280, 1536};
    for (int i = 0; i < 5; ++i) {
        cui_breakpoint token = (cui_breakpoint)(i + 1);
        CHECK(!cui_responsive_at_least(cui_responsive_query(thresholds[i] - 1, NULL), token));
        CHECK(cui_responsive_at_least(cui_responsive_query(thresholds[i], NULL), token));
    }
    cui_responsive r = cui_responsive_query(532, NULL);
    CHECK(cui_responsive_fits(r, 260, 260, 12));
    CHECK(!cui_responsive_fits(cui_responsive_query(531, NULL), 260, 260, 12));
    CHECK(!cui_responsive_fits(r, NAN, 1, 0));
    CHECK(!cui_responsive_fits(r, -1, 1, 0));
    CHECK(!cui_responsive_fits(r, 1, -1, 0));
    CHECK(!cui_responsive_fits(cui_responsive_query(NAN, NULL), 0, 0, 0));
    CHECK(!cui_responsive_fits(cui_responsive_query(FLT_MAX, NULL), FLT_MAX, FLT_MAX, 0));
    CHECK(cui_responsive_fits(cui_responsive_query(0, NULL), 0, 0, 0));
    CHECK(!cui_responsive_fits(r, 1, 1, -1));
    CHECK(!cui_responsive_fits(r, INFINITY, 1, 0));
    CHECK(cui_responsive_value(r, CUI_BREAKPOINT_MD, 12, 24) == 12);
    cui_breakpoints custom = {200, 400, 600, 800, 1000};
    r = cui_responsive_query(600, &custom);
    CHECK(r.valid && r.breakpoint == CUI_BREAKPOINT_LG);
    CHECK(cui_responsive_value(r, CUI_BREAKPOINT_MD, 12, 24) == 24);
    custom.md = 100;
    CHECK(!cui_responsive_query(600, &custom).valid);
    custom = (cui_breakpoints){200, 400, 600, 800, NAN};
    CHECK(!cui_responsive_query(600, &custom).valid);
    custom.xxl = INFINITY;
    CHECK(!cui_responsive_query(600, &custom).valid);
    custom = (cui_breakpoints){-1, 400, 600, 800, 1000};
    CHECK(!cui_responsive_query(600, &custom).valid);
    custom = (cui_breakpoints){0, 0, 0, 0, 0};
    CHECK(cui_responsive_query(0, &custom).breakpoint == CUI_BREAKPOINT_2XL);
    CHECK(!cui_responsive_query(-1, NULL).valid);
    CHECK(!cui_responsive_query(NAN, NULL).valid);
    CHECK(!cui_responsive_query(INFINITY, NULL).valid);
    CHECK(!cui_responsive_at_least(cui_responsive_query(NAN, NULL), CUI_BREAKPOINT_BASE));
    CHECK(!cui_responsive_at_least(r, (cui_breakpoint)99));
    return 0;
}
