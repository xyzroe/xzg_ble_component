/* Pause of Bluetooth: the state machine, without FreeRTOS (tested on the host, host_test/test_pause.c). */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define BP_MAX_MS_DEFAULT 120000u /* xzg_ble_pause(0) */

typedef struct {
    uint8_t req;    /* xzg_ble_pause() calls without their xzg_ble_resume() */
    bool paused;    /* the owner task has stopped Bluetooth */
    uint32_t until; /* the owner resumes by itself at this time, even with req > 0 */
} bp_sm_t;

typedef enum { BP_NONE, BP_STOP, BP_START } bp_do_t;

/* A pause is asked for: the deadline is the latest of all callers (a second caller must not lose his time). */
static inline void bp_sm_request(bp_sm_t *s, uint32_t now, uint32_t max_ms)
{
    const uint32_t u = now + (max_ms ? max_ms : BP_MAX_MS_DEFAULT);
    if (!s->req || (int32_t)(u - s->until) > 0) s->until = u;
    if (s->req < 255) s->req++;
}

static inline void bp_sm_release(bp_sm_t *s)
{
    if (s->req) s->req--;
}

/* Owner task, every round: what it has to do now. Timed out: all requests are dropped. */
static inline bp_do_t bp_sm_step(bp_sm_t *s, uint32_t now)
{
    if (s->req && (int32_t)(now - s->until) >= 0) s->req = 0;
    if (s->req && !s->paused) return BP_STOP;
    if (!s->req && s->paused) return BP_START;
    return BP_NONE;
}
