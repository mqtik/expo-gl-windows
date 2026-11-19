#pragma once

#ifndef NOMINMAX
#define NOMINMAX 1
#endif

#include <GLES3/gl3.h>
#include <GLES2/gl2ext.h>

#include <cstdio>

void ExglWindowsLog(const char *format, ...);

#define EXGLSysLog(fmt, ...) ExglWindowsLog("EXGL: " fmt, ##__VA_ARGS__)
