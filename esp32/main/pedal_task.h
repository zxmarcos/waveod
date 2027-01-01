/*
 * The task that owns the pedal: it runs the operations the screen asks for and reports what plays. Nothing else
 * calls the core's box.
 */
#pragma once

#include <stddef.h>

enum report { REPORT_STATE, REPORT_PRESETS, REPORT_MESSAGE, REPORT_NET, REPORT_NETWORKS };

struct report_msg {
    enum report kind;
    char *text;                     /* malloc'd: the receiver frees it */
};

void pedal_task_start(void);
/* from any task: run an operation soon (dropped when too many wait) */
void pedal_call(const char *name, const char *args);
/* the next thing to show, without waiting; 0 = none */
int pedal_report(struct report_msg *out);
