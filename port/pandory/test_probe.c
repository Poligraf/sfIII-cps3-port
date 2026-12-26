/* test_probe.c  Test builds only (-DSFN_PANDORY_TEST=ON, never shipped): the game's own input words and credits,
 * read after each frame, for the button test (tests/buttons_test.sh). */
#include "types.h"
#include "work.h"

void sfn_test_probe(int* v) {
    v[0] = p1sw_0;
    v[1] = p2sw_0;
    v[2] = syssw_0;
    v[3] = credit_1p;
    v[4] = credit_2p;
    v[5] = G_No0;
    v[6] = Play_Type;
    v[7] = test_flag;
}
