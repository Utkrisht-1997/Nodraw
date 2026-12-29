// SPDX-License-Identifier: GPL-3.0-or-later
#include "seed.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

static int failures = 0;

static void check(bool passed, const char *description)
{
    printf("%s: %s\n", passed ? "ok" : "FAILED", description);
    failures += !passed;
}

int main(void)
{
    printf("Seed   blade length 20 to 30   guard width 7 to 15   taper 0 to 0.5\n");
    for (uint32_t seed = 0; seed < 10; seed++) {
        printf("%4d   %12g   %19g   %18.3f\n", (int)seed, seed_pick(seed, "blade", 5, 0, 20, 30),
            seed_pick(seed, "guard", 5, 0, 7, 15), seed_pick(seed, "blade", 5, 3, 0, 0.5));
    }

    // Rolls a die 6000 times, each time with another seed.
    int counts[7] = {0};
    int same_as_last = 0, same_name = 0, same_setting = 0;
    bool fractions_fit = true;
    for (uint32_t seed = 0; seed < 6000; seed++) {
        const int roll = (int)seed_pick(seed, "die", 3, 0, 1, 6);
        counts[roll >= 1 && roll <= 6 ? roll : 0]++;
        same_as_last += roll == (int)seed_pick(seed + 1, "die", 3, 0, 1, 6);
        same_name += roll == (int)seed_pick(seed, "dig", 3, 0, 1, 6);
        same_setting += roll == (int)seed_pick(seed, "die", 3, 1, 1, 6);
        const double fraction = seed_pick(seed, "die", 3, 0, 0.5, 2);
        fractions_fit = fractions_fit && fraction >= 0.5 && fraction < 2;
    }
    bool fair = counts[0] == 0;
    for (int i = 1; i <= 6; i++) {
        printf("%d was rolled %d times\n", i, counts[i]);
        fair = fair && counts[i] > 850 && counts[i] < 1150;
    }
    check(fair, "every number comes up about equally often");
    printf("The same roll again: %d, %d and %d times\n", same_as_last, same_name, same_setting);
    check(abs(same_as_last - 1000) < 150, "the next seed gives an unrelated value");
    check(abs(same_name - 1000) < 150, "so does another name");
    check(abs(same_setting - 1000) < 150, "and so does another setting");
    check(fractions_fit, "values with fractions stay between the two numbers");
    check(seed_pick(5, "die", 3, 0, 4, 4) == 4, "a range of one number gives that number");
    check(seed_pick(1, "blade", 5, 0, 0, 999999) == 224565 && seed_pick(70000, "blade", 5, 0, 0, 999999) == 719577,
         "the values are the same on every computer");
    return failures == 0 ? 0 : 1;
}
