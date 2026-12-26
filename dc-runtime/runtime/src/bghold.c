/* bghold.h */
#include "bghold.h"

int bghold_want(int *away, const bghold_in *in) {
    if (!in->windowed || !(in->forced || (in->option && !in->scripted)) || (in->ours && !in->iconic)) {
        *away = 0;
        return 0;
    }
    if (in->iconic) *away = BGHOLD_AWAY;
    else if (*away < BGHOLD_AWAY) ++*away;
    return *away >= BGHOLD_AWAY && !in->busy;
}
