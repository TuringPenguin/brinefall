#ifndef BRINE_TEST_SUITES_H
#define BRINE_TEST_SUITES_H
#ifdef NDEBUG
#undef NDEBUG // Test actions and checks must also run with release flags.
#endif
#include <assert.h>

// Each test file exposes one suite. tests.c runs them all.
void testSimulation(void);
void testView(void);
void testAudio(void);
void testTelemetry(void);
#endif
