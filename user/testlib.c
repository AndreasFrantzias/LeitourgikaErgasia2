// Helpers for the project's test programs.

#include "kernel/types.h"
#include "user/user.h"

static int failures;

// Run one test case in a child process, so that a crash in one case
// doesn't stop the others. The case passes if the child exits with 0.
void
runcase(char *name, void (*fn)(void))
{
  int pid;

  pid = fork();
  if (pid < 0) {
    printf("%s: FAIL fork failed\n", name);
    failures++;
    return;
  }
  if (pid == 0) {
    fn();
    exit(0);
  }
  if (waitstatus() == 0) {
    printf("%s: OK\n", name);
  } else {
    printf("%s: FAIL\n", name);
    failures++;
  }
}

// Wait for a child and return its exit status. A failed wait() returns
// 1, which counts as neither success (0) nor a killed child (-1).
int
waitstatus(void)
{
  int status;

  if (wait(&status) < 0)
    return 1;
  return status;
}

// Inside a test case: fail the case with msg unless cond holds.
void
expect(int cond, char *msg)
{
  if (!cond) {
    printf("  %s\n", msg);
    exit(1);
  }
}

// Print the summary line that grade.py waits for.
void
testsdone(void)
{
  printf(failures == 0 ? "ALL TESTS PASSED\n" : "SOME TESTS FAILED\n");
  exit(failures != 0);
}
