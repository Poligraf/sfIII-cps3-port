#!/bin/sh
# Builds and runs keys_test.c, then the mutants: each must FAIL, or the test proves nothing.
cd "$(dirname "$0")" || exit 1
T=$(mktemp -d) || exit 1
cc -O1 -Wall -I.. keys_test.c -o "$T/ok" && "$T/ok" || { echo "REAL RUN FAILED"; rm -rf "$T"; exit 1; }
bad=0
mutant() {   # name, sed expression
    mkdir -p "$T/m"; sed "$2" ../pandory_keys.h > "$T/m/pandory_keys.h"
    cmp -s ../pandory_keys.h "$T/m/pandory_keys.h" && { echo "MUTANT $1: sed changed nothing"; bad=1; return; }
    cc -O1 -I"$T/m" keys_test.c -o "$T/mut" 2>"$T/err" || { echo "MUTANT $1: does not compile"; cat "$T/err"; bad=1; return; }
    if "$T/mut" > "$T/mut.out" 2>&1; then echo "MUTANT $1: SURVIVED (test too weak)"; bad=1; else echo "mutant $1: caught ($(grep -c FAIL "$T/mut.out") FAIL lines)"; fi
}
mutant holdback2   's/#define PK_HOLD_BACK 6 /#define PK_HOLD_BACK 2 /'
mutant nocancel    's/    f->blocked = 1;/    f->blocked = 0;/'
mutant b_is_kick   's/{ PK_SC_B, PK_MP }/{ PK_SC_B, PK_LK }/'
mutant d_unmapped  's/{ PK_SC_D, PK_LK }, { PK_SC_E/{ 0, 0 }, { PK_SC_E/'
mutant p2_swap     's/{ PK_SC_L, PK_MP }/{ PK_SC_L, PK_HP }/'
mutant quit_on_c   's/{ PK_SC_A, PK_SC_B, PK_SC_D }/{ PK_SC_A, PK_SC_B, PK_SC_C }/'
mutant sent_to_game 's/s->consumed\[sc\] = 1;/s->consumed[sc] = 0;/'
mutant nopulse     's/#define PK_PULSE 5 /#define PK_PULSE 1 /'
rm -rf "$T"
[ "$bad" = 0 ] && echo "mutants ok" || { echo "MUTANT PROBLEM"; exit 1; }
