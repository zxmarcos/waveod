#include "PythonRuntime.h"

#include <Python/Python.h>
#include <stdio.h>
#include <stdlib.h>

int waveod_run_script(const char *home, const char *script, const char *report)
{
    PyPreConfig preconfig;
    PyConfig config;
    PyStatus status;

    setenv("WAVEOD_REPORT", report, 1);

    PyPreConfig_InitIsolatedConfig(&preconfig);
    preconfig.utf8_mode = 1;
    status = Py_PreInitialize(&preconfig);
    if (PyStatus_Exception(status))
        return -1;

    PyConfig_InitIsolatedConfig(&config);
    config.write_bytecode = 0; /* the bundle is signed: nothing may be written into it */
    config.use_system_logger = 1;
    status = PyConfig_SetBytesString(&config, &config.home, home);
    if (!PyStatus_Exception(status))
        status = Py_InitializeFromConfig(&config);
    PyConfig_Clear(&config);
    if (PyStatus_Exception(status))
        return -1;

    FILE *file = fopen(script, "r");
    int result = file ? PyRun_SimpleFileEx(file, script, 1) : -1;
    PyEval_SaveThread(); /* other threads may run Python from here on */
    return result;
}
