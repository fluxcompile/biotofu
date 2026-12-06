/* Threads, as fibers: nothing runs at the same time. A thread above the main one's priority runs from the moment it is
   resumed until it waits, and again after every retrace. One below runs in small steps while the main thread waits. */

#include "os_types.h"
#include "platform/pc.h"

#include <string.h>
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#define MAIN_PRIO 16
#define MAX_THREADS 8
#define STACK_SIZE 0x40000

enum { FREE, CREATED, RUNNING, ENDED };

typedef struct PC_THREAD {
  void *id; /* the game's OSThread */
  void *(*func)(void *);
  void *arg;
  void *result;
  void *fiber;
  void *back; /* fiber that switched to this one */
  long prio;
  int state;
  int asked; /* times OSIsThreadTerminated was called after the end */
} PC_THREAD;

static PC_THREAD threads[MAX_THREADS];
static PC_THREAD *cur; /* NULL on the main thread */
static void *main_fiber;

static PC_THREAD *find(void *id) {
  int i;

  for (i = 0; i < MAX_THREADS; i++) {
    if (threads[i].state != FREE && threads[i].id == id) {
      return &threads[i];
    }
  }
  return NULL;
}

static void WINAPI entry(void *arg) {
  PC_THREAD *t = arg;

  t->result = t->func(t->arg);
  t->state = ENDED;
  SwitchToFiber(t->back);
}

static void run(PC_THREAD *t) {
  PC_THREAD *old = cur;

  if (!main_fiber) {
    main_fiber = ConvertThreadToFiber(NULL);
  }
  if (!t->fiber) {
    t->fiber = CreateFiber(STACK_SIZE, entry, t);
    if (!t->fiber) {
      pc_fatal("can't create a fiber");
    }
  }
  t->back = old ? old->fiber : main_fiber;
  cur = t;
  SwitchToFiber(t->fiber);
  cur = old;
}

int pc_thread_is_main(void) {
  return cur == NULL;
}

/* Called where a thread waits. */
void pc_thread_wait(void) {
  SwitchToFiber(cur->back);
}

/* Called where a thread could be interrupted. */
void pc_thread_poll(void) {
  if (cur->prio >= MAIN_PRIO) {
    SwitchToFiber(cur->back);
  }
}

void pc_threads_retrace(void) {
  int i;

  for (i = 0; i < MAX_THREADS; i++) {
    if (threads[i].state == RUNNING && threads[i].prio < MAIN_PRIO && &threads[i] != cur) {
      run(&threads[i]);
    }
  }
}

/* One step of the threads below the main one. Says whether there are any. */
int pc_threads_idle(void) {
  int i, n = 0;

  for (i = 0; i < MAX_THREADS; i++) {
    if (threads[i].state == RUNNING && threads[i].prio >= MAIN_PRIO) {
      run(&threads[i]);
      n++;
    }
  }
  return n;
}

long OSCreateThread(void *thread, void *(*func)(void *), void *arg, void *stack, ulong size, long prio, ushort attr) {
  PC_THREAD *t = find(thread);
  int i;

  for (i = 0; i < MAX_THREADS && !t; i++) {
    if (threads[i].state == FREE) {
      t = &threads[i];
    }
  }
  for (i = 0; i < MAX_THREADS && !t; i++) {
    if (threads[i].state == ENDED) {
      t = &threads[i];
    }
  }
  if (!t || t == cur) {
    pc_fatal("too many threads");
  }
  if (t->fiber) {
    DeleteFiber(t->fiber);
  }
  memset(t, 0, sizeof(*t));
  t->id = thread;
  t->func = func;
  t->arg = arg;
  t->prio = prio;
  t->state = CREATED;
  return 1;
}

long OSResumeThread(void *thread) {
  PC_THREAD *t = find(thread);

  if (t && t->state == CREATED) {
    t->state = RUNNING;
    if (t->prio < MAIN_PRIO) {
      run(t);
    }
  }
  return 1;
}

long OSIsThreadTerminated(void *thread) {
  PC_THREAD *t = find(thread);

  if (!t) {
    return 1;
  }
  /* On the console loading takes many frames, and the game counts on some passing: say no a few times first. */
  if (t->state == ENDED && t->asked < 10) {
    t->asked++;
    return 0;
  }
  return t->state == ENDED;
}

long OSJoinThread(void *thread, void **val) {
  PC_THREAD *t = find(thread);

  while (t && t->state == RUNNING) {
    pc_idle();
  }
  if (val) {
    *val = t ? t->result : NULL;
  }
  return 1;
}

long OSCheckActiveThreads(void) {
  return 1;
}
