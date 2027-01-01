#pragma once

/* Starts the embedded interpreter and runs one script. `home` holds lib/python3.x, `report` is the file the
   script writes. Returns 0, or -1 when the interpreter did not start or the script raised. */
int waveod_run_script(const char *home, const char *script, const char *report);
