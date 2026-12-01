/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DROMEDAR) */
/* The parameter table as JSON (for tools/make_presets.py):   cc -o /tmp/pd tools/params_dump.c dsp/params.c -lm */
#include "../dsp/dr.h"
#include <stdio.h>

int main(void)
{
    printf("[\n");
    for (int i = 0; i < DR_NPARAM; i++) {
        const dr_param_t *d = dr_param_info(i);
        printf(" {\"i\": %d, \"id\": \"%s\", \"kind\": %d, \"count\": %d, \"def\": %.6f, \"choices\": [", i, d->id, d->kind, d->count, d->def);
        if (d->kind == PK_CHOICE)
            for (int k = 0; k < d->count; k++) printf("%s\"%s\"", k ? ", " : "", d->choice[k]);
        printf("]}%s\n", i + 1 < DR_NPARAM ? "," : "");
    }
    printf("]\n");
    return 0;
}
