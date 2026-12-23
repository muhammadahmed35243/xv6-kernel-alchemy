# Kernel Alchemy: Recompiling xv6 with Custom Modifications

Operating Systems final semester project, Air University.
Author: **Muhammad Ahmed**

This repository is a modified version of MIT's [xv6-riscv](https://github.com/mit-pdos/xv6-riscv) teaching operating system. It adds new system calls, process lifecycle instrumentation, a priority-based CPU scheduler, kernel semaphores with priority-aware wakeup, and fixes for the two classic problems of priority scheduling: starvation (aging) and priority inversion (priority inheritance). Every change comes with a user-space test program.

---

## Table of contents

1. [Project overview](#1-project-overview)
2. [Environment and toolchain](#2-environment-and-toolchain)
3. [Building and running](#3-building-and-running)
4. [Feature summary](#4-feature-summary)
5. [How a system call works in xv6](#5-how-a-system-call-works-in-xv6)
6. [Task 7: `getsyscount()`](#6-task-7-getsyscount)
7. [Task 8: `getsyscount(n)`, per-call counts](#7-task-8-getsyscountn-per-call-counts)
8. [Task 9: `setpriority(pid, priority)`](#8-task-9-setprioritypid-priority)
9. [Task 10: Process lifecycle instrumentation](#9-task-10-process-lifecycle-instrumentation)
10. [Task 11: Priority scheduler](#10-task-11-priority-scheduler)
11. [Extra: Semaphores and mutexes](#11-extra-semaphores-and-mutexes)
    - [11b. Fixing starvation and priority inversion](#11b-fixing-starvation-and-priority-inversion)
12. [Task 12: Testing](#12-task-12-testing)
13. [Debugging the kernel with GDB](#13-debugging-the-kernel-with-gdb)
14. [Files changed](#14-files-changed)
15. [Known limitations](#15-known-limitations)
16. [Credits](#16-credits)

---

## 1. Project overview

| Area | What was done |
|---|---|
| Understanding xv6 | Built and booted stock xv6, traced `getpid()` from user space into the kernel, studied `struct proc`, the boot sequence, and attached GDB to the running kernel |
| New system calls | `getsyscount`, `setpriority`, `sem_open`, `sem_wait`, `sem_post`, `sem_close`, `setlog` |
| Instrumentation | Kernel logs for `fork`, `exec`, `exit` and `wait`, which can be switched on and off |
| Scheduler | Round-robin replaced with priority scheduling (round-robin among equal priorities) |
| Synchronisation | Counting semaphores and mutexes for user programs, waking the highest-priority waiter first |
| Scheduler fixes | **Aging** prevents starvation; **priority inheritance** prevents priority inversion |
| Testing | One test program per feature, an `alltests` runner, and the stock `usertests` suite |

The features are designed to connect to each other:

```
getsyscount  ──counts──▶  every system call, including the new semaphore calls
setpriority  ──sets────▶  p->priority
scheduler    ──uses────▶  p->priority to choose who gets the CPU
sem_post     ──uses────▶  p->priority to choose who gets the lock
aging        ──raises──▶  p->priority of processes that wait too long
inheritance  ──lends───▶  a waiter's priority to the process holding the lock
```

---

## 2. Environment and toolchain

| Component | Version used |
|---|---|
| Host | Ubuntu 22.04 LTS (VMware Workstation VM) |
| Cross-compiler | `riscv64-linux-gnu-gcc` 11.4.0 |
| Emulator | `qemu-system-riscv64` 6.2.0 |
| Debugger | `gdb-multiarch` 12.1 |

Install everything:

```bash
sudo apt update
sudo apt install -y git build-essential gdb-multiarch qemu-system-misc \
                    gcc-riscv64-linux-gnu binutils-riscv64-linux-gnu
```

Verify:

```bash
riscv64-linux-gnu-gcc --version
qemu-system-riscv64 --version
gdb-multiarch --version
```

**Why a cross-compiler and an emulator?** The host CPU is x86-64, but xv6 targets RISC-V. The cross-compiler produces RISC-V machine code on an x86 machine, and QEMU emulates a RISC-V computer (`virt` board, 128 MB RAM, 3 harts) to run it.

### Note on the xv6 version

The latest upstream xv6-riscv requires **QEMU 7.2 or newer**, but Ubuntu 22.04 ships QEMU 6.2. This project is therefore based on the last upstream commit before 1 September 2023, which boots correctly on QEMU 6.2:

```bash
git clone https://github.com/mit-pdos/xv6-riscv.git
cd xv6-riscv
git checkout -b viva2 $(git rev-list -n 1 --before=2023-09-01 riscv)
```

---

## 3. Building and running

```bash
make qemu            # build and boot with 3 CPUs
make qemu CPUS=1     # boot with 1 CPU (best for scheduler demos)
make qemu-gdb        # boot paused, waiting for GDB
make clean           # remove all build output
```

- `make` compiles the kernel (`kernel/kernel`) and builds the file-system image (`fs.img`) containing every user program listed in `UPROGS` in the `Makefile`.
- Inside xv6, press **Ctrl + P** to list processes (PID, state, name, priority).
- To quit QEMU, press **Ctrl + A**, release, then press **X**.

---

## 4. Feature summary

### New system calls

| # | System call | Description |
|---|---|---|
| 22 | `int getsyscount(int n)` | `n = 0`: total system calls since boot. `n > 0`: how many times system call `n` was made. Invalid `n`: `-1` |
| 23 | `int setpriority(int pid, int priority)` | Set a process's priority (0 = highest, 20 = lowest). Returns the old priority, or `-1` |
| 24 | `int sem_open(int value)` | Create a semaphore with a starting value. Returns its id, or `-1` |
| 25 | `int sem_wait(int id)` | P / down: block while the value is 0, then decrement it |
| 26 | `int sem_post(int id)` | V / up: increment the value and wake the highest-priority waiter |
| 27 | `int sem_close(int id)` | Free a semaphore |
| 28 | `int setlog(int on)` | Turn the lifecycle logs on (`1`) or off (`0`) |
| 29 | `int setsched(int aging, int inherit)` | Turn aging and priority inheritance on (`1`) or off (`0`) |

### Test programs

| Program | Tests |
|---|---|
| `syscounttest` | Tasks 7 and 8 |
| `prioritytest` | Task 9 |
| `lifecycletest` | Task 10 |
| `schedtest` | Task 11 |
| `semtest` | Semaphores and mutexes |
| `fixtest` | Starvation and priority inversion, each with the fix off and on |
| `alltests` | Runs all of the above and reports PASSED or FAILED |

---

## 5. How a system call works in xv6

Every new system call in this project follows the same path as `getpid()`:

```
user program: getpid()
   │
   ▼  user/usys.S (generated by user/usys.pl)
   li a7, SYS_getpid        # put the system call number in register a7
   ecall                    # trap into the kernel (user mode → supervisor mode)
   │
   ▼  kernel/trampoline.S : uservec
   save all user registers into p->trapframe, switch to the kernel page table
   │
   ▼  kernel/trap.c : usertrap()
   scause == 8 → it is a system call
   p->trapframe->epc += 4   # resume after the ecall instruction
   │
   ▼  kernel/syscall.c : syscall()
   num = p->trapframe->a7
   p->trapframe->a0 = syscalls[num]()    # look up and call the handler
   │
   ▼  kernel/sysproc.c : sys_getpid()
   return myproc()->pid
   │
   ▼  usertrapret() → userret → sret
   back in user mode; the return value is in register a0
```

Adding a system call means touching six places:

| File | Purpose |
|---|---|
| `kernel/syscall.h` | The call's number |
| `kernel/syscall.c` | `extern` declaration and entry in the `syscalls[]` table |
| `kernel/sysproc.c` | The kernel handler (`sys_...`) |
| `user/user.h` | The user-space declaration |
| `user/usys.pl` | Generates the assembly stub (`li a7, N` / `ecall` / `ret`) |
| `Makefile` | Adds the test program to `UPROGS` |

Arguments are read in the kernel with `argint(i, &x)` or `argaddr(i, &x)`, which take them from the saved registers `a0`, `a1`, ... in the trapframe.

---

## 6. Task 7: `getsyscount()`

**Goal:** count every system call made since boot.

**Design:** every system call passes through `syscall()` in `kernel/syscall.c`, so a global counter is incremented there, once per valid call.

```c
uint64 syscall_count = 0;   // total system calls since boot
...
if(num > 0 && num < NELEM(syscalls) && syscalls[num]) {
    __sync_fetch_and_add(&syscall_count, 1);
    ...
```

**Why atomic?** xv6 runs on 3 CPUs. A plain `syscall_count++` is a read-modify-write, and two CPUs doing it at the same moment can lose an update. `__sync_fetch_and_add` compiles to RISC-V's atomic `amoadd` instruction, so the increment cannot be interrupted.

---

## 7. Task 8: `getsyscount(n)`, per-call counts

**Goal:** extend the same system call to take an argument.

**Design:** an array keeps one counter per system call number:

```c
uint64 syscall_counts[32];  // count for each system call number
...
__sync_fetch_and_add(&syscall_counts[num], 1);
```

The handler reads its argument with `argint`:

```c
uint64
sys_getsyscount(void)
{
  int n;
  argint(0, &n);              // first argument, from register a0
  if(n == 0)
    return syscall_count;     // total
  if(n < 0 || n >= 32)
    return -1;                // reject invalid input
  return syscall_counts[n];
}
```

**Security point:** the kernel must never trust input from user space. Without the bounds check, a program could pass a large `n` and make the kernel read memory outside the array.

**Expected output of `syscounttest`:**

```
Total : before 120, after 127, difference 7
getpid: before 0, after 5, difference 5
...
Invalid number 99 returns: -1
```

The total grows by 7: five `getpid` calls plus the two `getsyscount` calls between the readings.

---

## 8. Task 9: `setpriority(pid, priority)`

**Goal:** give every process a priority that the scheduler can use.

**Changes:**

| Where | Change |
|---|---|
| `kernel/proc.h` | New field `int priority;` in `struct proc` |
| `allocproc()` | Every new process starts at priority **10** |
| `fork()` | A child **inherits** its parent's priority |
| `procdump()` | Ctrl + P shows `prio=N base=M` (current and base priority, see section 11b) |
| `setpriority()` in `proc.c` | Searches the process table for the pid, holding each process's lock, the same pattern as `kill()` |
| `sys_setpriority()` | Reads two arguments with `argint(0)` and `argint(1)` and rejects priorities outside 0–20 |

**Expected output of `prioritytest`:**

```
My pid is 3. Old priority 10, new priority 3
Child 4 inherited priority 3, changed it to 15
Invalid priority 50 returns: -1
Unknown pid 999 returns: -1
```

---

## 9. Task 10: Process lifecycle instrumentation

**Goal:** make the life of every process visible.

| Event | Location | Log line |
|---|---|---|
| Birth | `fork()` in `proc.c` | `[fork] pid 2 (sh) created child pid 3` |
| New program | `exec()` in `exec.c` | `[exec] pid 3 now running ls` |
| Death | `exit()` in `proc.c` | `[exit] pid 3 (ls) exited with status 0` |
| Cleanup | `wait()` in `proc.c` | `[wait] pid 2 collected zombie child pid 3` |

This shows the state transitions from `struct proc`:

```
fork:  UNUSED → USED → RUNNABLE
exec:  same process, new program (the PID does not change)
exit:  → ZOMBIE (finished, exit status kept in p->xstate)
wait:  parent reads the status → UNUSED (slot freed)
```

The boot sequence is visible too:

```
[exec] pid 1 now running init
[fork] pid 1 (init) created child pid 2
[exec] pid 2 now running sh
```

The logs are controlled by the global `lifecycle_log` and the `setlog()` system call, so long tests (and `usertests`) can run without thousands of log lines.

---

## 10. Task 11: Priority scheduler

**Before:** xv6 used round-robin. Each CPU walks the process table and runs the next `RUNNABLE` process, ignoring importance.

**After:** each CPU runs the `RUNNABLE` process with the **smallest priority number**.

```c
// Pass 1: find the RUNNABLE process with the best (smallest) priority.
for(int i = 0; i < NPROC; i++){
  p = &proc[(start + i) % NPROC];
  acquire(&p->lock);
  if(p->state == RUNNABLE && (best == 0 || p->priority < best_prio)){
    best = p;
    best_prio = p->priority;
  }
  release(&p->lock);
}

// Pass 2: run it, if no other CPU took it in the meantime.
acquire(&best->lock);
if(best->state == RUNNABLE){
  best->state = RUNNING;
  c->proc = best;
  swtch(&c->context, &best->context);
  c->proc = 0;
  start = (best - proc + 1) % NPROC;   // round-robin among equals
}
release(&best->lock);
```

**Design decisions:**

- **Two passes with a re-check.** With 3 CPUs, another CPU may take the chosen process between finding it and running it, so its state is checked again under its lock.
- **Round-robin among equals.** The search starts just after the last process this CPU ran, so processes with the same priority take turns.
- **Preemption.** The timer interrupt calls `yield()` every tick, which returns control to `scheduler()` so it can choose again.

**Expected output of `schedtest`** (run with `make qemu CPUS=1`):

```
>>> priority 1 (pid 6) finished at tick 66
>>> priority 10 (pid 5) finished at tick 73
>>> priority 15 (pid 4) finished at tick 80
```

The children are created in the order 15, 10, 1, but finish in the order 1, 10, 15. With 3 CPUs, each child gets its own CPU, so priority has no visible effect. That is why the demo uses 1 CPU.

`schedtest` turns aging off with `setsched(0, 1)` while it runs, so it shows pure priority scheduling. Section 11b shows what aging changes.

---

## 11. Extra: Semaphores and mutexes

**Goal:** give user programs a way to synchronise. xv6 has spinlocks inside the kernel, but nothing for user programs.

### Implementation (`kernel/sem.c`)

A table of 16 semaphores, each with:

```c
struct sem {
  struct spinlock lock;   // protects used and value
  int used;
  int value;
};
```

```c
// P / down
acquire(&s->lock);
while(s->value == 0)
  sleep(s, &s->lock);     // block; atomically releases s->lock
s->value--;
release(&s->lock);

// V / up
acquire(&s->lock);
s->value++;
wakeup_best(s);           // wake the highest-priority waiter
release(&s->lock);
```

**Key points:**

- **Blocking, not busy waiting.** A spinlock keeps the CPU spinning, which is fine for very short kernel sections. A user program can hold a lock for a long time, so `sem_wait` sleeps and lets the CPU run something else.
- **No lost wakeups.** `sleep(chan, lock)` releases the lock and puts the process to sleep in one atomic step, so a `sem_post` cannot run between the check and the sleep. The `while` loop re-checks the value after waking.
- **A mutex is a semaphore with initial value 1.**
- **Priority-aware wakeup.** xv6's normal `wakeup()` wakes every sleeper on a channel. The new `wakeup_best()` in `proc.c` wakes only the sleeper with the best priority, so important processes get both the CPU and locks first.

### Demos in `semtest`

| Demo | Shows |
|---|---|
| 1a: no mutex | Three processes print at once and the letters interleave: a **race condition** |
| 1b: with mutex | The same code inside `sem_wait`/`sem_post` prints three clean lines |
| 2: ordering | A semaphore starting at 0 makes the child always run after the parent |
| 3: counting | A semaphore starting at 2 lets at most 2 of 5 workers in at once |
| 4: priority wakeup | Waiters with priorities 15, 10, 1 get the lock in the order 1, 10, 15 |

At the end, `semtest` prints how many times `sem_wait` and `sem_post` were called, using `getsyscount` from task 8.

xv6 processes do not share memory, so the console is used as the shared resource in demo 1.

---

## 11b. Fixing starvation and priority inversion

Priority scheduling has two classic weaknesses. Both are fixed here, and the new system call `setsched(aging, inherit)` switches each fix on or off so the difference can be demonstrated.

### Priority fields in `struct proc`

| Field | Meaning |
|---|---|
| `basepriority` | The priority set with `setpriority()`. It never changes on its own |
| `priority` | The current priority the scheduler uses. Aging can improve it and inheritance can boost it |
| `donated` | A priority borrowed from a waiting process, or `NODONATION` (99) if none |
| `waitticks` | Ticks spent `RUNNABLE` without getting the CPU |

`setpriority()` now sets `basepriority`, new processes start with base 10, and a child copies its parent's base priority.

### Problem 1: Starvation, fixed with aging

**Problem:** with strict priority, a long-running high-priority process can keep a low-priority process off the CPU forever.

**Fix:** the timer interrupt (`clockintr()` in `trap.c`) calls `age_procs()` on every tick. Every 3 ticks that a process waits in `RUNNABLE`, its current priority improves by one:

```c
if(p->state == RUNNABLE){
  p->waitticks++;
  if(p->waitticks >= AGE_TICKS && p->priority > 0){
    p->priority--;
    p->waitticks = 0;
  }
}
```

When the scheduler finally picks an aged process, it resets it:

```c
best->waitticks = 0;
best->priority = min(best->basepriority, best->donated);
```

So a starving process gets a turn now and then, and then goes back to its real priority. The scheduler prints `[aging] pid N runs at priority X (base Y) after waiting` when this happens.

### Problem 2: Priority inversion, fixed with priority inheritance

**Problem:**

1. **L** (priority 15) takes a mutex.
2. **H** (priority 1) needs the mutex and blocks.
3. **M** (priority 5, no lock) is more important than L, so it runs instead of L.
4. H is now stuck behind M, although H is the most important process.

This bug caused repeated system resets on NASA's Mars Pathfinder in 1997.

**Fix:** each semaphore remembers its **holder**. In `sem_wait`, before sleeping, a waiter with a better priority lends it to the holder:

```c
if(inherit_enabled && s->holder && p->priority < h->priority){
  h->priority = p->priority;          // L temporarily runs at H's priority
  if(p->priority < h->donated)
    h->donated = p->priority;
}
```

L now beats M, finishes its critical section and calls `sem_post`, which restores its own priority:

```c
if(s->holder == me){
  me->donated = NODONATION;
  me->priority = me->basepriority;
}
```

The kernel logs both steps: `[inherit] pid H (prio 1) waits for pid L: boosting it 15 -> 1` and `[inherit] pid L releases sem 0: priority back to 15`.

### Demo: `fixtest` (run with `make qemu CPUS=1`)

| Scenario | Fix OFF | Fix ON |
|---|---|---|
| Starvation: HOG (priority 1, 300 ticks) vs LOW (priority 15, about 4 ticks of work) | LOW finishes only after the HOG, at about +300 ticks | LOW finishes long before the HOG |
| Inversion: L holds the lock, H waits, M hogs the CPU | M finishes first; H gets the lock only after M and L | L is boosted and releases the lock; H gets the lock before M finishes |

The exact tick numbers differ between runs. The order of events is what shows each fix working.

## 12. Task 12: Testing

### Run every project test

```
$ alltests
========== syscounttest: PASSED ==========
========== prioritytest: PASSED ==========
========== lifecycletest: PASSED ==========
========== schedtest: PASSED ==========
========== semtest: PASSED ==========
========== fixtest: PASSED ==========
```

`alltests` runs each test with `fork` + `exec` + `wait` and checks its exit status.

### Regression test

```
$ usertests -q
...
ALL TESTS PASSED
```

`usertests` is xv6's own test suite (memory, files, pipes, fork, exec, and more). Passing it shows the kernel changes did not break existing behaviour. With lifecycle logging on it takes much longer because of the extra output.

---

## 13. Debugging the kernel with GDB

One-time setup:

```bash
echo "add-auto-load-safe-path $HOME/xv6-riscv/.gdbinit" >> ~/.gdbinit
```

Terminal 1:

```bash
make qemu-gdb
```

Terminal 2:

```bash
gdb-multiarch kernel/kernel
(gdb) break syscall
(gdb) continue
(gdb) bt                 # shows usertrap → syscall
(gdb) next
(gdb) next
(gdb) p p->name
(gdb) p num
(gdb) p *p               # the whole struct proc
```

To follow the boot process:

```
(gdb) p $pc              # 0x1000: QEMU's reset code
(gdb) break main
(gdb) continue
(gdb) break userinit
(gdb) continue
```

### Boot sequence

```
QEMU → 0x80000000 → entry.S  (a stack per CPU)
     → start.c   (machine mode setup, mret into supervisor mode)
     → main.c    (memory, paging, processes, traps, disk, file system)
     → userinit  (first process: initcode)
     → scheduler (every CPU, forever)
     → initcode  exec("/init")
     → init      opens the console, forks sh
     → sh        prints $
```

---

## 14. Files changed

| File | Changes |
|---|---|
| `kernel/syscall.h` | System call numbers 22–29 |
| `kernel/syscall.c` | Table entries, global and per-call counters |
| `kernel/sysproc.c` | Handlers for all new system calls |
| `kernel/proc.h` | `priority`, `basepriority`, `donated` and `waitticks` fields in `struct proc` |
| `kernel/proc.c` | Default and inherited priority, `setpriority()`, lifecycle logs, priority scheduler, `wakeup_best()`, `lifecycle_log`, `age_procs()`, aging reset in the scheduler |
| `kernel/exec.c` | `[exec]` log |
| `kernel/trap.c` | The timer interrupt calls `age_procs()` every tick |
| `kernel/sem.c` | **New:** semaphore implementation, with priority inheritance |
| `kernel/defs.h` | Declarations for the new kernel functions |
| `kernel/main.c` | Calls `seminit()` at boot |
| `user/user.h`, `user/usys.pl` | User-space declarations and stubs |
| `user/syscounttest.c`, `prioritytest.c`, `lifecycletest.c`, `schedtest.c`, `semtest.c`, `fixtest.c`, `alltests.c` | **New:** test programs |
| `Makefile` | `sem.o` and the new test programs |

To list every change against upstream:

```bash
git diff mit/riscv --stat
```

---

## 15. Known limitations

- **Fixed aging rate.** Priority improves by one every 3 ticks of waiting (`AGE_TICKS`). The rate is a compile-time constant, not tuned per workload.
- **Single-level priority inheritance.** Donations are not tracked per lock. If a process holds two mutexes, releasing one restores its base priority even if a waiter on the other is still donating. Real systems track donations per lock (nested inheritance).
- **Semaphores are global and not reference-counted.** They are not freed automatically when a process exits; programs must call `sem_close`.
- **Log interleaving.** With several CPUs printing at once, log lines can mix together.

---

## 16. Credits

- Based on [xv6-riscv](https://github.com/mit-pdos/xv6-riscv) by Frans Kaashoek, Robert Morris and Russ Cox (MIT PDOS), used under its MIT licence.
- Reference: *xv6: a simple, Unix-like teaching operating system* (the xv6 book).
