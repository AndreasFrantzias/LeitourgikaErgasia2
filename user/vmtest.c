// Tests for the page tables exercise: pgdump() and memstat's resident.

#include "kernel/types.h"
#include "kernel/riscv.h"
#include "kernel/memstat.h"
#include "user/user.h"

#define NLAZY 64

// memstat() into a struct filled with junk first, so that a kernel that
// doesn't set resident fails the sanity check.
void
getstat(struct memstat *st)
{
  memset(st, 0xff, sizeof(*st));
  expect(memstat(st) == 0, "memstat() failed");
  expect(st->resident > 0 && st->resident <= st->size,
         "resident is not between 1 and size");
}

void
pgdump_levels(void)
{
  expect(pgdump() == 0, "pgdump() failed");
}

void
resident_lazy(void)
{
  struct memstat a, b, c;
  char *p;

  getstat(&a);
  // Every page below sz is mapped, except the guard page (no PTE_U).
  expect(a.resident == a.size - 1, "resident is not size - 1");
  p = sbrklazy(NLAZY * PGSIZE);
  expect(p != SBRK_ERROR, "sbrklazy() failed");
  getstat(&b);
  expect(b.size == a.size + NLAZY, "size did not grow");
  expect(b.resident == a.resident, "resident changed without a page fault");
  for (int i = 0; i < 3; i++)
    p[i * PGSIZE] = 1;
  getstat(&c);
  expect(c.resident == a.resident + 3, "resident did not grow by 3");
}

void
resident_touch(void)
{
  struct memstat a, b;
  char *p;

  getstat(&a);
  p = sbrklazy(NLAZY * PGSIZE);
  expect(p != SBRK_ERROR, "sbrklazy() failed");
  for (int i = 0; i < 10; i++)
    p[i * PGSIZE] = 1;
  getstat(&b);
  expect(b.resident == a.resident + 10, "resident did not grow by 10");
}

void
resident_free(void)
{
  struct memstat a, b;
  char *p;

  getstat(&a);
  p = sbrklazy(NLAZY * PGSIZE);
  expect(p != SBRK_ERROR, "sbrklazy() failed");
  for (int i = 0; i < 10; i++)
    p[i * PGSIZE] = 1;
  getstat(&b);
  expect(b.resident == a.resident + 10, "resident did not grow by 10");
  expect(sbrk(-NLAZY * PGSIZE) != SBRK_ERROR, "sbrk() failed");
  getstat(&b);
  expect(b.resident == a.resident, "resident did not return");
}

int
main(void)
{
  runcase("pgdump_levels", pgdump_levels);
  runcase("resident_lazy", resident_lazy);
  runcase("resident_touch", resident_touch);
  runcase("resident_free", resident_free);
  testsdone();
}
