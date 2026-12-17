// check.h - CHECK: counts, says where it failed, goes on. Every name and message in the tests is made up.
#pragma once
#include <stdio.h>
#include <unistd.h>
static int checks, failed;
#define CHECK(x) do { checks++; if (!(x)) { failed++; printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, #x); } } while (0)
#define WAIT(x, ms) do { for (int w_ = 0; w_ < (ms) / 5 && !(x); w_++) usleep(5000); CHECK(x); } while (0)
static inline int done(void) { printf("%d checks, %d failed\n", checks, failed); return failed != 0; }
