# cITRON
## Introduction to Kernel Programming

**ClassPad SH4A Edition · Version 1.00 · Programming Manual**

| Item | Description |
|---|---|
| Intended reader | A programmer familiar with C functions, pointers and arrays |
| Target system | ClassPad under ExQlem, standalone or HollyHock 3 |
| Related documents | [Service declarations](../src/kernel.h) · [Implementation profile](../specs/citron.md) · [Test catalog](../tools/kit/cases.txt) |

**Contents**　[1. First experiment](#1-first-experiment) · [2. Tasks](#2-tasks) · [3. Synchronization](#3-synchronization) · [4. Interrupts](#4-interrupts) · [5. Terminal](#5-terminal) · [6. Exercises](#6-exercises)

### Scope and notation

This manual describes the program supplied with it. cITRON implements selected
CTRON micro-C services. It also illustrates scheduling and communication
concepts familiar to µITRON programmers. The two specifications have different
interfaces. Use the prototypes in this edition when writing a cITRON program.

A service call is a C function through which a task requests work from the
kernel. Names in capitals denote services or constants. A return value of zero
normally denotes successful completion. A positive reason code explains why
a request could not be completed. An output argument receives a result through
a pointer. The caller should examine the return code before using that result.

## 1. First experiment

Consider the following fragment from the [power-on tests](../src/boot_tests.inc).

```c
unsigned word = 41;
/* The receiving task is already waiting. */
int er = SND_MSG(test_mail, sizeof word, &word);
```

What is the value of `word` on the next line? In this example it is **42**.
The sender has made no assignment to it since initialization. The receiving
task executed during the call, obtained the address of the word and added one.

**Figure 1.1　Execution of two tasks on one processor**

```text
        Device task                         Receiver task
        (lower precedence)                  (higher precedence)

        word = 41                           waiting in REL_MSG
        SND_MSG ------------ address ------> resumes
          |                                 *p = *p + 1
          |                                 WAI_EVF
          |<------------------------------- waits for bit 2
        SND_MSG returns
        word == 42
```

Only one task executes at a time. Each task has its own stack, so each can
stop in the middle of a function and later continue at the next instruction.
The kernel selects which stack and instruction address the processor shall
use next. This operation is called **dispatching**.

**Important.** The order in Figure 1.1 depends on the receiver's precedence
and its waiting state. Sending a pointer does not in general wait for its
use to finish. Here the sender remains inside the test until the receiver
has finished. In an application, arrange an acknowledgement before reusing
or releasing the storage.

### 1.1 Operating procedure

1. Obtain the citron artifact from a successful [build](https://github.com/TheRainbowPhoenix/pythonextra-nativetest/actions/workflows/exqlem.yml?query=branch%3Acitron).
2. In the directory containing the extracted files, start the ClassPad build of ExQlem.

   ```sh
   qemu-system-sh4eb -M classpad -kernel bare.elf -serial stdio
   ```

3. Observe the serial output. The line `LOCATE HANDOFF OK` records the
   experiment above. Wait for `READY`, then type a character. Observe both
   the LCD and the serial output.
4. For the add-in experiment, repeat with `hh3.elf`. After startup, send
   EOT (04 hexadecimal). The launcher should print `PE: APP_RETURN 00000000`.

The packed HH3 image contains a test launcher. The file `citron.hh3` alone
requires a loader. Physical hardware operation remains unverified.

## 2. Tasks

A task is a function together with the information required to resume it.
The [task control block](../src/tasks.c) contains the saved stack pointer,
entry address, name, state, scheduling rank, queue link and slice count.
Four task slots are provided. Each has a 2,048-byte stack.

**Table 2.1　Task states**

| State | Meaning | Example of transition |
|---|---|---|
| DORMANT | A task exists but has no active invocation | `STA_TSK` prepares its initial context |
| READY | The task can execute as soon as selected | The dispatcher selects it |
| RUNNING | The processor is executing the task | An unsatisfied receive with a wait enters WAIT |
| WAIT | The task requires an event or the passage of time | A sender or timer makes it READY |

Returning from the entry function makes a task dormant. Its ID remains
valid until deletion. A name is supplied by the program at creation. The
kernel supplies the ID used by subsequent calls. IDs may be reused.

### 2.1 Creation and activation

```c
int CRE_TSK(int name, void (*entry)(void),
            unsigned level, unsigned priority, int *id);
int STA_TSK(int id);
```

**Function**　Create a dormant task and start it in a separate operation.

**Parameters**　Specify a positive name, an entry function taking no arguments,
and a level and priority each equal to 0 or 1. Supply writable storage for the ID.

**Example**　The following fragment runs inside the device task.
All objects used by the receiver must already have been created.

```c
int id;
int er = CRE_TSK(8, receiver, 0, 1, &id);
if (er == 0)
    er = STA_TSK(id);
```

**Notes**　Activation may cause the new task to run before the caller
receives the return code. Initialize shared data before calling `STA_TSK`.

### 2.2 Order of execution

The rank is twice the level plus the priority. The dispatcher examines
the four ready queues in order 0, 1, 2, 3. The first entry in the first
nonempty queue is selected. A smaller rank has higher precedence.

At level 0 an interrupted task retains its place ahead of its peers.
At level 1 a task moves to the tail after four running timer ticks.
This is round-robin scheduling among tasks of equal rank. A continuously
ready task of higher precedence can still prevent lower-ranked work from running.

The console has rank 0. The device task has rank 2. The console can have
the highest precedence and still consume almost no processor time when
there is no input. The reason is that a waiting task occupies no ready queue.

## 3. Synchronization

### 3.1 Waiting for a condition

An **event flag** is a 16-bit pattern. Suppose that two independent
initialization operations set bits 0 and 1. The receiver requests both bits.

```c
unsigned pattern;
int er = WAI_EVF(test_flag, ALL_BITS, 3, NOLIMIT, &pattern);
```

| Operation | Pattern before | Pattern after | Receiver |
|---|---|---|---|
| Begin wait | 0000 | 0000 | WAIT |
| OR with 1 | 0000 | 0001 | WAIT |
| OR with 2 | 0001 | 0011 | Receives 0011 and runs |
| Completion without KEEP | 0011 | 0000 | Continues |

The table shows only the low four bits. Without `ALL_BITS`, any requested
bit suffices. `KEEP` preserves the pattern. In this port a failed poll may
also clear the pattern unless `KEEP` was specified. Repeated settings of
one bit do not count occurrences. Use a queue when every occurrence matters.

### 3.2 Passing information

```c
int SND_MSG(int id, int size, void *data);
int REL_MSG(int id, int limit, int *size, void **ptr);
int REM_MSG(int id, int capacity, void *dst, int limit, int *size);
```

**Function**　Send a message or receive the oldest message in a box.

| Mode at creation | Information stored by send | Receive service | Lifetime rule |
|---|---|---|---|
| LOCATE | Address and length | `REL_MSG` | Keep the original buffer alive until the consumer finishes |
| MOVE | Copy of the bytes | `REM_MSG` | The sender may reuse its buffer after a successful send |

A box holds at most eight entries of up to 16 bytes each. A full box
returns 8. A short MOVE destination returns 11 and leaves the message
queued. The receiver may retry with a larger buffer. Each box and each
flag admits one blocked receiver in this implementation.

For a longer-lived buffer, obtain a block from a named memory pool with
`ALC_MEM`. Allocation is in units of 256 bytes. Keep both the block ID and
its address for `FRE_MEM`. In [the startup routine](../src/terminal.c),
follow the title string from allocation through LOCATE delivery to release.

### 3.3 Completion of a wait

| Limit | Meaning |
|---|---|
| 0 | Poll once and return immediately |
| Positive | Wait up to the specified number of logical ticks |
| `NOLIMIT` (−1) | Wait without a time limit |

A timeout returns 21. A forced wake of an object waiter returns 50.
Deletion of a flag wakes its waiter with 17. The program can therefore
tell whether it received the requested information or lost the object
while waiting. The latter case is exercised by `FLAG DELETE OK`.

## 4. Interrupts

### 4.1 Switching context

A hardware timer can interrupt a task even when that task calls no service.
A task can also request dispatch by executing `TRAPA #32`. The two paths
share the register save and restore code in [switch.S](../src/switch.S).

**Figure 4.1　Processing of a timer interrupt**

```text
TMU0 underflow (event 0400 hexadecimal)
    |
    +-- Save 24-word context on the interrupted task's stack
    +-- Change to the interrupt stack
    +-- Acknowledge TMU0 and advance the tick count
    +-- Update ready queues and expire waits
    +-- Select a saved stack pointer
    +-- Restore registers and execute RTE
```

The selected pointer can belong to a different task. A newly activated
task has a prepared frame with its initial program counter in word 19
and status register in word 20. The same return instruction can therefore
start a new task or resume a suspended instruction sequence.

### 4.2 Interrupt masking and dispatch

A queue update may require several stores. If an interrupt observed a
half-completed update, it could select an invalid queue entry.
[LOCK](../src/lock.h) saves the old interrupt mask, raises it and arranges
for restoration at scope exit. An inner unlock preserves an outer lock.
The outermost unlock checks whether a higher-ranked task became ready.

The boot test masks interrupts and waits for TMU0's underflow flag.
The peripheral continues counting while the software clock stands still.
After restoration the software clock must advance. Independently, the
host counts event 0400 in ExQlem's interrupt trace.

A tick is the unit of kernel time. Its physical duration depends on the
input clock. `SET_TIM` changes the time reported by `GET_TIM`. Relative
timeouts use the underlying counter and remain independent of this offset.

## 5. Terminal

Bare startup establishes a stack and clears uninitialized storage.
HH3 startup enters through the launcher's argument vector and preserves
the caller's status register. Both paths enter `terminal`, initialize
devices, create the console and device tasks, and call `dispatch`.

To trace one keystroke, begin at `poll_devices` in [terminal.c](../src/terminal.c).

1. The device task reads the keyboard matrix and recognizes a new press.
2. `local_char` records the character for USB and calls `send_char`.
3. `SND_MSG` copies one byte to the console's MOVE box. The waiting
   console becomes ready.
4. On unlock, the console runs. Its earlier call to `REM_MSG` completes.
5. The console draws a glyph, transmits the byte through SCIF and issues
   another receive. The device task resumes.

TMU0 is interrupt-driven. The device task polls the keyboard, pen, serial
port and USB controller. A USB host can write a packet of up to 64 bytes
to endpoint 02 and read from endpoint 81 hexadecimal. Read the echo
before sending another packet. Local input shares the IN endpoint.

## 6. Exercises

**Problem 1.** Replace `ALL_BITS` with 0 in the test receiver. Which
operation wakes it? Predict the first missing serial marker before running.

**Problem 2.** Change the sender's word to 100 and adjust the check.
Then try MOVE delivery with a private receiving variable. Which variable
changes when the receiver adds one?

**Problem 3.** Find the two loops in `timeshare` and `poll_devices` that
wait for one another. Explain why a cooperative dispatcher could stop
there indefinitely. Which interrupt makes progress possible?

**Answers.** 1. The first OR wakes the receiver. Its pattern check rejects
1, so `AND WAIT OK` is absent. 2. LOCATE changes the sender's word to 101.
MOVE changes only the receiver's copy. 3. Neither loop yields. TMU0 rotates
the two level-1 tasks at the end of their slices.

For an independent experiment, run the [paired test kit](../tools/kit/README.md).
Compare `flag_after_miss` and `box_delete`. Explain why two different
return values can both be correct under the respective service definitions.
