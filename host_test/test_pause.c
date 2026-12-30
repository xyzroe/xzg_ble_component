// State machine of xzg_ble_pause(): cc -I../src test_pause.c && ./a.out
#include <assert.h>
#include <stdio.h>
#include "ble_pause_sm.h"

static bp_do_t step_done(bp_sm_t *s, uint32_t now)
{
    const bp_do_t d = bp_sm_step(s, now);
    if (d == BP_STOP) s->paused = true;
    if (d == BP_START) s->paused = false;
    return d;
}

int main(void)
{
    bp_sm_t s = {0};
    assert(step_done(&s, 0) == BP_NONE);
    // one pause, resumed by the caller
    bp_sm_request(&s, 1000, 60000);
    assert(step_done(&s, 1000) == BP_STOP && s.paused);
    assert(step_done(&s, 2000) == BP_NONE);
    bp_sm_release(&s);
    assert(step_done(&s, 3000) == BP_START && !s.paused);
    // nested: starts only after the last resume
    bp_sm_request(&s, 4000, 60000);
    bp_sm_request(&s, 4100, 60000);
    assert(step_done(&s, 4200) == BP_STOP);
    bp_sm_release(&s);
    assert(step_done(&s, 4300) == BP_NONE && s.paused);
    bp_sm_release(&s);
    assert(step_done(&s, 4400) == BP_START);
    // resume missing: the deadline starts it, a late resume does no harm
    bp_sm_request(&s, 10000, 5000);
    assert(step_done(&s, 10001) == BP_STOP);
    assert(step_done(&s, 14999) == BP_NONE);
    assert(step_done(&s, 15000) == BP_START && s.req == 0);
    bp_sm_release(&s);
    assert(s.req == 0 && step_done(&s, 15100) == BP_NONE);
    // the deadline is the latest of the callers; a short second one does not cut the first
    bp_sm_request(&s, 20000, 10000);
    bp_sm_request(&s, 21000, 1000);
    assert(s.until == 30000);
    assert(step_done(&s, 21000) == BP_STOP);
    assert(step_done(&s, 25000) == BP_NONE);
    assert(step_done(&s, 30000) == BP_START);
    // 0 = default; wrap of the ms counter
    bp_sm_request(&s, 0xFFFFFF00u, 0);
    assert(s.until == 0xFFFFFF00u + BP_MAX_MS_DEFAULT);
    assert(step_done(&s, 0xFFFFFF10u) == BP_STOP);
    assert(step_done(&s, 100) == BP_NONE);
    assert(step_done(&s, 0xFFFFFF00u + BP_MAX_MS_DEFAULT) == BP_START);
    // resume without pause: nothing
    bp_sm_release(&s);
    assert(step_done(&s, 1) == BP_NONE);
    puts("pause: ok");
    return 0;
}
