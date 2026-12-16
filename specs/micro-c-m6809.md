# Micro-C subset for M6809 manual

Transcription of supplied `uc-6809/MICROCT.TXT`, decoded from CP932. Original wording, including errors, retained. See original Word document for omitted material.

```text





Kernel Micro-C Subset for M6809 Manual




March 1997
Toshikazu Ohkubo


Contents

1.  Introduction
2.  Outline of Functions
3.  Implementation Scope
4.  Common Matters
4.1  Definitions of variable types
4.2  Error conditions
5.  Micro-C Subset System Calls
5.1  Features of CTRON-specification system calls
5.2  I/O functional interfaces for debugging support
(1)  S_PDATA
(2)  S_PDATA1
(3)  S_CRLF
(4)  S_SPACE
(5)  S_INCHA
(6)  S_OUTCH
(7)  S_OPNSTD
(8)  S_HEXIN
(9)  S_SHEX
(10)  S_DHEX
5.1  Parallel port I/O functional interfaces
(1)  S_PEEK
(2)  S_POKE

Appendix A　System Call Performance and Application Model
Appendix B  Circuit Diagram of Target System
Appendix C  Debug Monitor Manual

1. Introduction
Of the CTRON-specification kernel interfaces, the micro-C subset defines the minimum kernel subset. This interface subset, in keeping with the CTRON approach to functional subsetting, maintains compatibility with higher subsets.
This manual provides a functional explanation for users of this micro-C subset, and is also intended as a guide to its use, including various points to observe in OS implementation.
The OS implementation pointers are given in italics.
In the third edition of the CTRON kernel specifications (revised 1993), four system calls are added to the micro-C subset. These additional system calls provide message communications functions for move mode and for message box status reference, and memory management functions for allocating and freeing memory blocks from system space. These functions were added for the sake of full compatibility from the micro-C subset to upper subsets, because of their usefulness in making protocol processing programs. Although the present prototype OS does not support these functions, it should be relatively easy to add them; and it is to be hoped that readers will take up this challenge. For details of the specifications, please obtain the micro-C subset specifications from the TRON Association.
TRON Association Executive Office
Katsuta Building 5F
3-39, Mita 1-chome, Minato-ku, Tokyo 108
TEL +81-3-3454-3191  FAX +81-3-3454-3224
2. Outline of Functions
Essentially the kernel structural model is the same as that of higher subsets. The interfaces specified in the micro-C subset provide the following sets of functions.
(1)  Task management
The following 20 system calls are provided.
Task creation and deletion (2)
CREATE_TASK, DELETE_TASK
Task starting and termination (4)
START_TASK, TERMINATE_TASK, EXIT_TASK, EXIT_AND_DELETE_TASK
Task sleep, wakeup, wait, wait cancelation (4)
SLEEP_TASK, WAKEUP_TASK, WAIT_TASK, CANCEL_WAKEUP
Task scheduling suspension and resumption (2)
SUSPEND_TASK, RESUME_TASK
Task information acquisition and change (5)
GET_TASK_ID, GET_TASK_INFORMATION, GET_CALLING_TASK_INFORMATION, CHANGE_TASK_INFORMATION, CHANGE_CALLING_TASK_INFORMATION
Task abort-related system calls (3)
ABORT_TASK, DEFINE_TASK_EXIT_ROUTINE, REFER_ABORT_CODE
(2)  Task synchronization and communication
Five system calls are provided relating to event flags.
Event flag creation and deletion (2)
CREATE_EVENTFLAG, DELETE_EVENTFLAG
Event flag waiting and setting (2)
WAIT_EVENTFLAG, SET_EVENTFLAG
Event flag information acquisition (1)
GET_EVENTFLAG_ID
Five system calls are provided relating to message boxes.
Message box creation and deletion (2)
CREATE_MESSAGE_BOX, DELETE_MESSAGE_BOX
Message box send and receive functions (2)
SEND_MESSAGE, RECIEVE_MESSAGE_LOCATE_MODE
Message box information acquisition (1)
GET_MESSAGE_BOX_ID
(3)  Interrupt management
Five system calls are provided.
Interrupt masking and enabling (2)
DISABLE_INTERRUPT_MASK, ENABLE_INTERRUPT_MASK
Interrupt status referencing (1)
REFER_INTERRUPT_MASK_STATUS
Interrupt handler registration (1)
DEFINE_INTERRUPT_HANDLER
Interrupt handler exit (1)
EXIT_FROM_INTERRUPT_HANDLER
(4)  Timer management
Two system calls are provided.
System timer reading (1)
GET_TIME
System timer setting (1)
SET_TIME
(5)  Memory management
Seven system calls are provided.
Memory pool creation and deletion (2) 
CREATE_MEMORY_POOL, DELETE_MEMORY_POOL
Memory block allocation and release (2)
ALLOCATE_MEMORY, FREE_MEMORY
Memory pool information acquisition (2)
GET_MEMORY_POOL_ID, REFER_MEMORY_REMAINING_AMOUNT
Memory block information acquisition (1)
GET_MEMORY_BLOCK_SIZE
Altogether these make up 44 system calls. (In the latest Ver. 3 specifications, four system calls from upper subsets have been added bringing the total to 48.)
3. Implementation Scope
The CTRON kernel interfaces specify functions that are not dependent on the programming language, followed by language-specific OS interfaces geared to the target system. These language-specific interfaces are provided for the CHILL and ADA languages, standardized by the ITU for switching systems and similar applications, and also for the C language in wide use for system programming.
The interfaces provided for use with high-level languages are called language binding specifications.
As noted in the previous chapter, this OS implements the 44 system calls given in the Ver. 2 specifications. In addition, for the sake of monitor support functions for use with development support tools, system calls are provided for console communications, hexadecimal data I/O, character output routines and other support functions. Interfaces are further provided for parallel port information I/O.
The kernel of this OS is written in assembly language for performance reasons. While it is of course possible to access the kernel functions directly in assembly language, C-language binding interfaces are provided for C language users, since high-level language is preferable from the standpoint of application program portability.
This OS was assembled using the 2500 AD assembler. However, the 2500 AD C compiler 4.0x was not used due to a bug in parameter passing. The C language binding specification for this OS follows the register conventions of the Whitesmith cross-C compiler.
In the process of explaining the OS interfaces, this manual bases the explanations on the C language binding where necessary.
4. Common Matters
4.1 Definitions of variable types
The CTRON interfaces define variable types abstractly, with these abstract types being mapped to the actual types in system implementation. The reason for this approach is to allow ready adaptation to the processor and compiler implementation conditions of the system in which the variables are to be used, and also to improve software portability. (Depending on the compiler configuration method, the implementation may differ, for example, as to whether int is mapped to 16 bits or 32 bits. In both cases a type int_t is defined and the actual bit length is assigned when the OS is implemented.)
This OS defines the CTRON variable types as follows. These are specified in C language binding and are mapped in implementation to the actual system. Sample header files for this OS are given in Appendix E.
Basic approach
The following basic definitions are given in that this OS is targeted at an 8-bit processor.
(1)  ID-related variables defined as systag_t and the like use 8-bit representation (char).
(2)  Address-related variables defined as long_t and the like use 16-bit representation (int).
(3)  When a specific type is designated for other variables, the type designation is made explicitly.
Examples:
	Event flag pattern: 16 bits
	System timer, date variables: 32 bits
The specific type definitions are as follows.
int_t		char	8-bit
long_t		int	16-bit
systag_t	char	8-bit
tsktag_t	char	8-bit
flag_t		char	8-bit
location_t	int	16-bit
param_blk_t	int	16-bit

A condition for this implementation, quite naturally, is that upper compatibility be maintained in porting to upper processors.
4.2 Error conditions
The CTRON interfaces provide the ability to perform a strict check of input parameters and return an error when an erroneous processing request is made, in order to prevent system trouble due to anomolies arising in processing by the OS itself or related processing.
This error checking is useful when an application is being debugged. Once a system has been debugged and embedded in the target hardware, however, there is practically no possibility that a wrong parameter designation will be made, since the program is burned into ROM. The parameter error check becomes needless overhead in that case, of no more use.
In this OS, checks relating to resource size and status are made in the OS itself; but input parameter checking, which is not related directly to resource size or status, is taken care of by the binding routine. Overhead can then be reduced by substituting a binding routine with no parameter checking (relinking) when the software is embedded in the system.
A list of error codes is given in Appendix XX.
5. Micro-C Subset System Calls
5.1 Features of CTRON-specification system calls
The individual micro-C subset functions are detailed in the micro-C specification. Here we discuss features of the present OS implementation.
Task Management
1. CREATE_TASK
[Usage notes]
* For SYSTEM_WORK and USER_WORK, this OS allows only the default values set when the OS is assembled. If any other value is designated, parameter error is returned. If a binding routine with no error checking is used, the designation will be ignored without returning an error.
* The execution levels supported in this OS are 0 and 1. As task priorities, 0 or 1 may be designated for each execution level. If any other value is designated, parameter error is returned. If a binding routine with no error checking is used, the designation will be ignored without returning an error. In the CTRON full set, a task with the lowest execution level can be controlled by time slicing. This feature can be provided by means of the time slicing processing used in UNIX, etc., but is not implemented in this OS.
* When a task is created, a TCB area of 32 bytes and task work areas of 1 Kbyte (Extended OS work area, DP work area, stack work area and user work area) are allocated. The task work areas that can be referenced using GET_TIF are the starting addresses of the Extended OS work area and of the user work area.
* The upper limit on number of tasks that can be created is determined by designating the maximum task number when the OS itself is assembled, and at the same time designating the maximum number of task work areas.
* Designated program addresses are checked. If an OS ROM area or RAM area is designated, an error is returned.
2. START_TASK
[Usage notes]
* The parameters passed to a task can be looked at using GET_TIF/TIS, but with this OS it is also possible to implement this feature with practically the same interface as that for parameter passing to the main function.
main func(int argc,char arg[]):
argc  : parameter size
arg[] : parameter block

* The program running on a task (the MAIN FUNCTION in C) is designated by the CREATE_TASK system call. When it is necessary to change the processing of a task in DORMANT state depending on the START_TASK conditions, this is done by incorporating logic for branching the program based on parameters passed to the above-mentioned task.
main func (argn,arg)
{ switch (argc[0]) {
	case '0': func1(); break;
 	case '1': func2(); break;
	case '2': func3(); break;
	func_err ();
}

3. EXIT_TASK
[Usage notes]
This system call must always be used for exiting the calling task. In case of failure to issue this system call, assuming that it is the last part of a program, this OS has a guard function for forcibly terminating a task, corresponding to the RTS command in compiler generation.
4. EXIT_AND_DELETE_TASK
[Usage notes]
* An EXT_EXD_TASK system call must always be issued for exiting a task. In the CTRON specification there is no guarantee of processing in case one or the other system call is not used for task exit. In this OS, a forced abort processing program entry is loaded into the task stack during START processing. The C compiler generally compiles an RTS when a main function is terminated, so a check is made for a missing EXT/EXD_TSK and error processing is guaranteed.
* This system call is intended for declaring a task exit, and does not effect a return to the task context. For this reason, no return code is defined. Even if the program is written on the assumption that processing continues after this system call is issued, it is not subject to continued execution.
5. SUSPEND_TASK
[Usage notes]
* This system call is valid only for tasks in WAIT or READY state. If it is issued for a task in any other state, an error code to the effect that the task cannot be stopped (E_KT_SUS) is returned.
6. RESUME_TASK
[Usage notes]
* The extended interfaces for memory management are not specified in the micro-C kernel subset, and rollout/in processing is not supported. Only the forced shedule suspension function is supported in the micro-C subset. WAKEUP processing even for a task in SUSPEND_WAIT state goes to SUSPENDED_READY mode.
* Because of the above, in this OS the forced WAKEUP_FLAG setting with RESUME_TASK is ignored and forced RESUME processing is used instead.
7. WAKEUP_TASK
[Usage notes]
* WAKEUP_TASK forcibly wakes up all waiting events. In this OS, garbage collection processing for waiting events in the case of timer waiting, event flag waiting, message waiting and the like is performed inside the kernel. Wakeup by forced wakeup processing can be determined by the return code.
* The QUEUE conditions designation flag is ignored with this OS and QUEUE designation is always assumed.
* The CANCEL_WAKEUP system call cancels all WAKEUP events queued by this system call.
8. SLEEP_TASK
[Usage notes]
* This is the most primitive of the SLEEP functions for putting the calling task in WAIT state. Only the WAKEUP_TASK system call can be used to wake up a task put to sleep by this system call. No temporal check is possible. If a WAKEUP by another task is missed, the task will stay in wait state forever. When using this system call, due attention must be paid to this relationship with WAKEUP events.
9. TERMINATE_TASK
[no remarks]
10. DELETE_TASK
[Usage notes]
* If an exit routine has been defined, control is passed to the entry of that routine. The exit routine must be terminated using an EXT/EXD_TSK system call. If the exit routine fails to issue EXT/EXD_TSK, the CTRON specification does not guarantee the operation. This OS, however, introduces a check processing to deal with failure to issue EXT/EXD_TSK, in which case the routine is forcibly aborted. A double check is made to avoid getting into an endless loop due to nested aborts.
11. WAIT_TASK
[Usage notes]
* The time_unit supported by this OS is milliseconds (C_TU_MILLSEC) only. Error is returned for any other designations. If a binding routine without error check is used, waiting takes place assuming milliseconds.
* Timeout is detected by means of an error code.
* The type of time_value in this OS is not the int_t specified in CTRON but direct designation of unsigned int. Upward compatibility is assured with most implementations.
* Since time_value is 16-bit length, the maximum wait time is 65536 ms.
12. CANCEL_WAKEUP_TASK
[Usage notes]
* This system call is designed to cancel wakeup requests for tasks other than the calling task and tasks in NON_EXIST or DORMANT state, and to notify the WAKEUP count in this case. In principle there should be no WAKEUP queue for tasks in WAIT state, so this OS checks tasks in SUSPEND state and READY state.
* When the wakeup_count is other than 0, this indicates the existence of multiple WAKEUP processing, indicating the possibility that events that should be processed may be delayed or ignored. In particular, in the case of patterns where processing requests are made periodically by other tasks, the possibility of this cycle being disrupted is indicated. In such cases the wakeup_count value is referenced and a program is invoked for processing the left-over or delayed events.
13. DEFINE_TASK_EXIT_ROUTINE
[Usage notes]
* The entry of the designated program is checked. If it is in the ROM space of the OS or in a RAM area used by the OS, an error is returned indicating an exit routine designation error.
14. ABORT_TASK
[Usage notes]
* This system call does not return control to the caller. Continuation control is not possible even if the program assumes the continuation of processing after this system call.
* If a task exit routine has been defined, control is passed to that routine. For usage notes on task exit routines, see under TASK_TERMINATE and TASK_DELETE.
* Exception processing is outside the scope of the micro-C kernel interface functions, so no task exit exception is raised.
15. GET_TASK_ID
[Usage notes]
* The task name must be that of a task already created.
16. REFER_ABORT_CODE
[Usage notes]
* This system call is of use only inside a task exit routine. If the abort code is not defined, an undefined error code is returned.
17. GET_CALLING_TASK_INFORMATION 
[Usage notes]
* Individual information items cannot be designated in this OS.
* If individual items are designated, an implementation error is returned.
* Child tasks are handled by notifying only the ID of the first child task.
* Since "all items" are designated always, the information structure is specified for this case alone.
18. CHANGE_CALLING_TASK_INFORMATION 
[Usage notes]
* The only item designation supported is "all modifiable items.". The structure in this case is the same as that used for getting task information.
19. GET_TASK_INFORMATION 
[Usage notes]
* The same notes apply here as for GET_CALLING_TASK_INFORMATION.
20. CHANGE_TASK_INFORMATION 
[Usage notes]
* The same notes apply here as for CHANGE_CALLING_TASK_INFORMATION.
Event Flags
21. CREATE_EVENTFLAG 
[Usage notes]
* This OS maps the event-driven operation bit width long_t to 16-bit width.
* The CTRON kernel specification allows for abbreviation of event flag names, but this OS does not. A naming error is returned.
* No exception is raised for insufficient memory.
* The maximum number of event flags that can be created is determined by the maximum event flag value designated at system generation.
* An event flag requires a memory size of 16 bits.
* The OS uses four event flags for I/O control in debugging. The actual number of event flags available to users is therefore the SG value (when the OS is assembled) minus 4.
22. DELETE_EVENTFLAG 
[Usage notes]
* No exception is raised when an event flag is forcibly deleted while a task is waiting.
* If there is a waiting task when an event flag is forcibly deleted, forced wakeup processing is used to wake up the waiting task and an error code is returned indicating that the event flag was deleted.
23. SET_EVENTFLAG 
[Usage notes]
* The returned data for this system call consists of the flag pattern prior to the SET processing (PREVIOUS_PATTERN). If task B designates "0" as the SET_PATTERN for a flag set by task A and designates the OR condition for SET_OP, then task B can reference the data set by task A without changing the flag itself.
24. WAIT_EVENTFLAG 
[Usage notes]
* The time_limit for event flag waiting is set as follows:
 Positive integer: Time is watched with the designated value as upper limit.
 NOLIMIT (-1): No time limit is set.
 0: Immediate return without waiting.
* If WAIT_BIT_PATTERN is 0, a wait conditions error is returned.
* An event flag can be used for only one task at a time. If a previous task is waiting for the same event flag when this system call is issued, a "task already waiting" error is returned.
* If a task waiting for an event flag is forcibly awakened by a forced WAKEUP_TASK system call, a forced wakeup error code is returned.
* If an event flag is forcibly deleted while a task is waiting for it, an error to this effect is returned.
* The previous event flag pattern is notified in this system call as well. Based on this information, it is possible to notify information of long_t size. This system call differs from the SET_EVENTFLAG system call in that it enables synchronous communication by means of waiting.
* The type of time_limit in this OS is not the CTRON-specified int_t but direct designation of unsigned int. Upward compatibility is assured with most implementations.
* Since time_limit is 16-bit length and the unit is ms, the maximum wait time is 65536 ms.
25. GET_EVENTFLAG 
[Usage notes]
* This OS does not allow event flag names to be abbreviated; if the default NULLI is designated for eventflag_name, an event flag not created error code is returned.
Message Boxes
26. CREATE_MESSAGE_BOX 
[Usage notes]
* The micro-C kernel specification at the time this OS was implemented supported only locate mode.
* A 16-bit control table is allocated for a message box. The maximum number of message boxes that can be allocated is designated in system generation.
* This OS does not use priority.
* This OS supports only FIFO for task_queue.
* No exception is raised for insufficient memory.
* Abbreviating of message box names is not allowed.
27. DELETE_MESSAGE_BOX 
[Usage notes]
* If there are waiting tasks when a message box is forcibly deleted, all waiting tasks are sent notification of forced WAKEUP due to message box deletion.
* If there are waiting messages, the message box is deleted only after all messages have been dequeued.
28. SEND_MESSAGE 
[Usage notes]
* Since communication takes place in locate mode, messages are queued by allocating a queueing control block for each message. The total number of messages that can be queued depends on the maximum number of these control blocks, as designated in system generation.
* A queueing control block requires 8 bytes for each message.
29. RECEIVE_MESSAGE-LOCATE_MODE
[Usage notes]
* The time_limit for message box waiting is set as follows:
 Positive integer: Time is watched with the designated value as upper limit.
 NOLIMIT (-1): No time limit is set.
 0: Immediate return without waiting.
* A timeout exception is not raised.
* No move mode error code is returned.
* If a message box is forcibly deleted while there are waiting tasks, an error code to this effect is returned.
* The type of time_limit in this OS is not the CTRON-specified int_t but direct designation of unsigned int. Upward compatibility is assured with most implementations.
* Since time_limit is 16-bit length and the unit is ms, the maximum wait time is 65536 ms.
30. GET_MESSAGE_BOX_ID
[Usage notes]
* This OS does not allow message box names to be abbreviated; if the default NULLI is designated for box_name, an "event flag not created" error code is returned.
Interrupt Control
31. DISABLE_INTERRUPT 
[Variable definitions specific to this system call]
Interrupt classes are defined as follows for use in interrupt management system calls.
#define INT_C_IRQ	0
#define INT_C_FIRQ	1
#define INT_C_SWI1	2
#define INT_C_SWI2	3
[Usage notes]
* The following five interrupt classes are specified for this OS.
(0)  IRQ: An ordinary interrupt request. In this OS the interval timer MC6840 and serial interface MC6850 are assumed. It is also possible to define interrupt handlers where connection is made to different hardware and their interrupts are handled.
(1)  FIRQ: Fast interrupt request. This OS does not assume any particular hardware, and releases this class completely to the user.
(2)  SWI1: Software interrupt 1. This OS makes no particular provision other than releasing this class to the user.
(3)  SWI2: Software interrupt 2. This OS makes no particular provision other than releasing this class to the user.
* A hardware-based NMI (non-maskable interrupt) and SWI (software interrupt) are not released to the user as interrupt classes. NMI cannot be hardware-masked. This is an important interrupt used for a watchdog timer and other system checks, which is why it is not released to the user. SWI is used for passing control to this OS, and is not released so as to avoid contention.
* If interrupt masking takes place in between task waiting, system deadlock can occur. Essentially, interrupts should be masked only for the minimum necessary time in task processing, in between specific processing.
* If interrupts are masked carelessly, this can lead to delays or other problems from the standpoint of guaranteeing response time and performing cyclic processing. Masking time should be set with all due consideration given to these conditions.
32. ENABLE_INTERRUPT 
[Usage notes]
* In hardware, interrupts have the following priority:
 IRQ > FIRQ > SWI1 > SWI2
 System call interfaces are specified for each interrupt class; but depending on the priority of physical interrupts, it is possible to enable interrupts that are low in terms of system call level and still not have interrupts executed, if the upper class is not enabled. Care needs to be taken in this regard.
33. REFER_INTERRUPT_MASK_STATUS
[Variable definitions specific to this system call]
STATUS	interrupt masked: OFF
		interrupt enabled: ON
#define OFF	0
#define ON	1
[Usage notes]
* This system call is used to show the interrupt masking conditions for logical interrupt classes. For this reason there is no mapping to physical interrupt masking conditions. The same usage notes apply as for ENABLE_INTERRUPT.
34. DEFINE_INTERRUPT_HANDLER
[Usage notes]
* The entry address of the interrupt handler is checked. If it is in the ROM space of the OS or in a RAM area used by the OS, an error is returned.
* The CTRON micro-C kernel specification defines interrupt classes only and does not specify individual interrupt sources, so the processing is ignored. This should always be set to 0 for upward compatibility.
* Interrupt source-specific information cannot be obtained.
* Interrupt source-specific error codes are not generated.
35. EXIT_FROM_INTERRUPT_HANDLER
[Usage notes]
* Return from an interrupt handler requires processing for return from the interrupt processing context and mode; it is not possible to return as from a subroutine. This system call must always be used for return from an interrupt handler. Failure to issue this system call is a major bug, therefore this OS checks to prevent runaway operation in the system and passes control to intialization processing.
* A return point designation to the system is handled as a transition to initialization processing.
Timer Management 
36. GET_TIME
[Usage notes]
* day_value and time_value are designated as long because of direct awareness of 32-bit length. This designation generally guarantees upward compatibility.
* Time and date in the CTRON specification are returned as milliseconds from 0:0:0 and as days from January 1, 1995. This OS makes no date setting at initialization, so the SET_TIME system call must be used to set data at that point in time.
* A reference not possible status does not occur, and there is no error code.
37. SET_TIME
[Usage notes]
* day_value and time_value are designated as long because of direct awareness of 32-bit length.
* This system call should be used immediately after system initialization.
* A setting not possible status does not occur, and there is no error code.
Memory Management 
38. CREATE_MEMORY_POOL
[Variable definitions specific to this system call]
All defaults in this OS are on the 0 side.
* System space/task space distinction
#define C_SYSTEM_A 	0;
#define C_TASK_A		1;

* Memory allocacation wait or not 
#define C_NONQUEUE_A	0;
#define C_QUEUE_A  	2;

* Memory allocation priority to task (task priority) 
#define C_FIFO_A		0;
#define C_PRIORITY_A  	4;

* Memory allocation request priority (memory request size)
#define C_FIRST_A  	0;
#define C_MPLCOUNT_A  	8;

* ODP object or not in virtual space 
#define C_NONODP_A 	0;
#define C_MPLODP_A	16;
[Usage notes]
* This OS allows only the system default memory pool attributes. This means there is no system space memory attribute, and no queuing when memory cannot be allocated (for this reason the priority approach to memory allocation is also invalid), and there is no ODP attribute since the micro-C kernel does not take into account virtual memory.
* Pool allocation takes place system wide in 256-byte units. Error is returned if other designations are made.
* Memory pool names cannot be abbreviated; a "name in use" error code is returned if they are.
* No exception is raised for insufficient memory.
39. DELETE_MEMORY_POOL
[Usage notes]
* When a memory pool is released, it is forcibly deleted even if the memory is in use. The existence of tasks using the memory must be confirmed before this system call is issued. When a memory pool is deleted while memory is still in use, and the memory pool is reallocated to a task, memory conflict can occur among processes resulting in a system anomoly.
* When a memory pool is released, all the memory blocks taken from that memory pool are released. Thereafter memory block-related (??) system calls all are invalid and error is returned. The previous note, however, should be noted carefully.
* This OS does not support memory allocation queueing, so there is no READY processing of waiting tasks.
* Since there are no tasks waiting for memory allocation, there are no error codes intended for waiting tasks.
40. GET_MEMORY_POOL_ID
[Usage notes]
* When a memory pool is allocated, the memory pool name cannot be abbreviated. If the name is abbreviated, a "memory pool not created" error code is returned.
41. REFER_MEMORY_REMAINING_AMOUNT
[Usage notes]
* The value returned for this system call does not guarantee the amount of memory that can be allocated by a subsequent memory allocation system call. Some of the memory may be taken instead by other system calls, such as by task preemption or for interrupt processing.
42. ALLOCATE_MEMORY
[Usage notes]
* Since there is no waiting for memory allocation, a time_limit designation is invalid and is ignored, with no related error code being generated.
* As a function for allocating the maximum memory space, this function allocates the largest remaining contiguous blocks. It does not give the remaining memory in the pool.
43. FREE_MEMORY
[Usage notes]
* A memory block is forcibly freed even if the memory is in use.
* Before issuing this system call, it must be confirmed that no memory is in use. When a memory block is deleted while memory is still in use, and is reallocated to a task, memory conflict can occur among processes resulting in a system anomoly.
44. GET_MEMORY_BLOCK_SIZE
[Usage notes]
* This system call is used to confirm the allocated memory size when a maximum size is designated with the allocate_memory system call.

5.2 I/O functional interfaces for debugging support
This OS supports RS-232C port I/O for debugging use. The CTRON interfaces include an I/O control interface specification. Here, however, in order to provide as simple an interface as possible, the debugging support interface is conformed to the ASSIST09 format.
Note that although this system is based on the ASSIST09 format, interfaces are provided from both the standpoints of (1) use in a multitasking environment and (2) the interfaces from the C language (C language binding interfaces).
This OS supports two RS-232C ports. Concurrent I/O from two tasks is possible. Support for three or more RS-232C ports is possible by user extension.
(1) S_PDATA
[Function]
Outputs the designated character string to a standard output device opened by the task. The last code in the string must be the EOD code. By default the EOD code is "0", but "04" is used when compatibility with ASSIST09 is desired.
void S_PDATA( &string);

INPUT PARAMETER:
char  	*string

OUTPUT PARAMETER:
None.
[Usage notes]
* The last code in the string must be the EOD code.
* The EOD code can be designated when the OS is assembled.

(2) S_PDATA1
[Function]
Outputs CR/LF and then the designated character strin, to a standard output device opened by the task. The last code in the string must be the EOD code.
void S_PDATA1 (&string);

INPUT PARAMETER:
char  	*string

OUTPUT PARAMETER:
None.
[Usage notes]
* The last code in the string must be the EOD code.
* The EOD code can be designated when the OS is assembled.

(3) S_CRLF
[Function]
Outputs CR/LF to a standard output device opened by the task.
void S_CRLF();

INPUT PARAMETER: 
None.

OUTPUT PARAMETER:
None.
[Usage notes]
* NULL_PADDING (output of NULL to adjust timing) is used for CR/LF output. The NULL code can be changed when the OS is assembled in case a NULL code-sensitive terminal is used.

(4) S_SPACE
[Function]
Outputs a one-character space to a standard output device opened by the task.
void S_SPACE（）；

INPUT PARAMETER: 
None.

OUTPUT PARAMETER:
None.
[Usage notes]
* Only one-byte character code spaces are output in this OS.

(5) S_INCHA
[Function]
Reads a one-byte character code of one character from a standard input device opened by the task.
char S_INCHA();

INPUT PARAMETER: 
None.

OUTPUT PARAMETER:
RETURN VALUE char
[Usage notes]
* A NULL character is ignored and the next character is read.

(6) S_OUTCH
[Function]
Outputs a one-byte character code to a standard output device opened by the task.
void S_OUTCH(CHAR);

INPUT PARAMETER:
CHAR char

OUTPUT PARAMETER:
None.
[Usage notes]
* Any character code can be output.

(7) S_OPNSTD
[Function]
Maps the task to the designated standard I/O device.
void S_OPNSTD(STD#);

INPUT PARAMETER:
STD# char

OUTPUT PARAMETER:
None.

#define TTY0  0	/* logical standard i/o 0 channel */
#define TTY1  1	/* logical standard i/0 1 channel */

[Usage notes]
* The OS does not control contention between I/O processing and this system call.
* Contention control between tasks is not performed. A device may be opened by multiple tasks, but care must be taken to avoid I/O contention. 

(8) S_HEXIN
[Function]
Reads a hexadecimal code up to the delimiter (space or CR) from the standard input device opened by this task and returns a 16-bit integer.
int S_HEXIN();

INPUT PARAMETER: 
None.
OUTPUT PARAMETER:
RETURN VALUE int
[Usage notes]
* Input is terminated if a character code other than a hexadecimal character code or delimiter is read. If there is no hexadecimal input, a RETURN VALUE of 0 is returned.
* Hexadecimal code of greater than 4 digits can be read, but the upper overflow is ignored.

(9) S_SHEX
[Function]
Outputs an 8-bit variable indicated by the designated pointer as 2-digit hexadecimal, to the standard output device opened by the task.
void S_SHEX(&data);

INPUT PARAMETER: char *data

OUTPUT PARAMETER:
None.
[Usage notes]
* Following the 2-digit hexadecimal output, a space is output. Note that sequential hexadecimal output is not supported.

(10) S_DHEX
[Function]
Outputs a 16-bit variable indicated by the designated pointer as 4-digit hexadecimal, to the standard output device opened by the task.
void S_DHEX(&data);

INPUT PARAMETER: int *data

OUTPUT PARAMETER:
None.
[Usage notes]
* Following the 4-digit hexadecimal output, a space is output. Note that sequential hexadecimal output is not supported.

5.3 Parallel port I/O functional interfaces
This OS supports parallel ports of 8 bits x 2 ports each, for experimental use. The interface supports the BASIC language. Support is in a format based on a direct address access interface.
(1) S_PEEK
[Function]
Reads 8-bit data from the designated parallel port. The output port and input port are independent.
char S_PEEK(port_id);

INPUT PARAMETER: port_id

OUTPUT PARAMETER 
RETURN VALUE char
[Usage notes]
* Since external devices are not synchronized, the processing for latching low-speed data must be handled by software.
* When, for example, chattering processing is not handled by hardware, as in keyboard input, processing is necessary such as for latching data by software timing.

(2) S_POKE
[Function]
Writes 8-bit data to the designated parallel port. The output port and input port are independent.
void S_POKE(port_id,data);

INPUT PARAMETER:
port_id  char
data char
[Usage notes]
* Since synchronization with an external circuit is not provided, an external circuit must be used if synchronization is required.
* Output data is latched and held at the output port until the next data comes.
* An external circuit must be used to read the output result.
Appendix A  System Call Performance and Application Model
Omitted for text file.


Appendix B  Circuit Diagram of Target System
Omitted for text file

Appendix C Debug monitor Manual

Debug monitor for Micro C Kernel for M6809 is similar commands of Assis09 provided by Motorola Inc.
This Monitor is implemented by re-entrant feature, This monitor can run on the each task concurrently
This Monitor provides following commands.

D Adrs1 Adrs2 :Display command shows the memory contents specified by Adrs1 and Adrs2
R             :Register command shows current registers of running task.
M Adrs        :Memory command shows and modify the contents of memory specified by Adrs.
C Adrs        :Call command calls specified subroutine by Adrs.



24
```
