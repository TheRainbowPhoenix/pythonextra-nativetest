# COSMOPOLITAN 3.3 manual

Transcription of supplied `uc-x86/COSMOM~1.TXT`, decoded from CP932. Original wording, including errors, retained. See original Word document for omitted material.

```text
1996.01.08
1997.02.09
Hitoshi Inaba
CTRON (C Subset OS Manual
((C Contest Entry No. 102)
~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Entry Number: 102
Program Name: COSMOPOLITAN
Specification Version Number: 3.00.00.00 (and 2.00.00.00)
Implementation Version Revision Number: 3.3

Operating Conditions
Supported computer system: IBM PC/AT[*1] compatible hardware
		MS-DOS[*2] compatible OS
Supported environment
Processor: iAPX86[*3] compatible CPU
Memory: 640KB or more
Cache: internal or external both optional
Development environment and language 
C language (K&R C[*4], ANSI C)
Compiler: Borland C++ Version 3.00[*5.1]
Borland Turbo C++ VERSION 4.0[*5.2]

Tools used
Tool
Program Name
Author
Filer
FILMTN
Kenji Ishida
Editor
SE3
Kyoto School of Computer Science, Information Science Lab
GREP
grep
Free Software Foundation
DIFF
diff
Free Software Foundation
AWK
jgawk
Free Software Foundation, Yoshitomo (?) Tanaka
Communication software
WTERM
Hiroshi Inoue, Shigeru Sekiguchi
Function structure display
ft
Tatsuhiko Doushou
Printing program
lpr
Hitoshi Inaba

I would like to take this opportunity to thank the above authors for the use of these programs.
[*1] IBM PC/AT is a registered trademark of IBM Corporation.
[*2] MS-DOS is a registered trademark of Microsoft Corporation.
[*3] iAPX86 is a registered trademark of Intel Corporation.
[*4] Kernighan & Ritchie C.
[*5.1] Borland C++ is a registered trademark of Borland International, Inc.
[*5.2] Borland Turbo C++ is a registered trademark of Borland International, Inc.
[**] The other products mentioned herein are trademarks or registered trademarks of their respective companies.

Installation procedure
Kernel initialization
(1)  Declare and define sg_t type structure, set each member, and issue a KA_INI_SYS() system call.
(2)  Initialize the system clock and the hardware.
(3)  Issue a KA_STA_SYS() system call.
Compilation
(1)  Change the current drive to the one where the source program is located.
 C:\>a:[Enter]
(2)  (a) Making a load module for debugging
 Enter as follows on the command line.
 When Borland C++ Version 3.00 is used:
 A:\>bcc -DDebug krbench.c[Enter]
 When Borland Turbo C++ Version 4.0 is used:
 A:\>tcc -DDebug -w- krbench.c[Enter]
 
 (b) Making a load module for performance measurement
 Enter as follows on the command line.
 When Borland C++ Version 3.00 is used:
 A:\>bcc krbench.c[Enter] 
 When Borland Turbo C++ Version 4.0 is used:
 A:\>tcc -w- krbench.c[Enter] 
(Here [Enter] means to press the Enter key.)

Implementation-dependent matters
By default, int_t is defined as a signed 16-bit type, and long-t as a signed 32-bit type. These types can be changed as needed by editing the file common.h.
It is not possible to designate C_TU_MICROSEC as the time_unit parameter of system call WAI_TSK(). An E_KT_TIMUNI error will result if this designation is made.
If the system call timeout is set to other than NOWAIT or NOLIMIT, the time settings will be rounded up to the nearest D_SYSCLK_CYCLE unit.
Architecture-dependent system calls
COSMOPOLITAN includes two architecture-dependent system calls.
	KA_INI_SYS()	kernel reinitialization
	KA_STA_SYS()	starting the initialized kernel
These are explained below.
-------------------------------------------------------------------------

4.3 Kernel reinitialization
(1)  Name: INITIATE_SYSTEM (sg)
 Short name: KA_INI_SYS
(2)  Function:
 Performs kernel initialization and reinitialization.
(3)  Input information:
 sg: (system tag) Starting address of a structure containing system generation settings.
(4)  Output information: 
 None.
(5)  Remarks:
 When software is ported, measures must be taken to deal with the system-specific functional conditions.
(6)  Error information
 None.
C language binding
(1)  Format 
 e_reason_t	KA_INI_SYS(sg);
(2)  Input information 
 sg_t	  *sg;
(3)  Output information 
 None.
-------------------------------------------------------------------------
4.4 Notice of initialization completion
(1) Name: START_SYSTEM (sg)
 Short name: KA_STA_SYS
(2)  Function:
 Starts the initialized or reinitialized kernel.
(3)  Input information:
 sg: (system tag) Starting address of a structure containing system generation settings.
(4)  Output information: 
 None.
(5)  Remarks:
 When software is ported, measures must be taken to deal with the system-specific functional conditions.
(6)  Error information
 None.

C language binding
(1)  Format 
 e_reason_t	KA_STA_SYS(sg);
(2)  Input information 
 sg_t	  *sg;
(3)  Output information 
 None.

-------------------------------------------------------------------------
Writing interrupt handlers
When an interrupt handler is raised by a system using COSMOPOLITAN, a couple of points must be observed, as follows.
* Use the keyword interrupt when declaring or defining a function as an interrupt handler.
* Write the COSMOPOLITAN-specific system call KA_ENT_INH() at the beginning of the interrupt handler.
Designating the interrupt attribute results in the saving and return of all registers, with the IRET command used for return.
The KA_ENT_INH() system call is explained below.
Start of interrupt handler
(1)  Name: ENTER_INTERRUPT_HANDLER
 Short name: KA_ENT_INH
(2)  Function:
 (1) Saving all registers (as the case may be)
 When a compiler without interrupt keyword is used, all CPU registers are saved. (Note, however, that this measure cannot necessarily be taken in all cases, requiring another method to be used.)
 (2) Saving stack pointer in TCB (as the case may be)
 When dispatch is required due to the running of an interrupt handler, and the task to be executed has been switched, the stack pointer is saved in the interrupted task's TCB to enable return to that task afterward. Depending on how this stack pointer save is implemented, the system call EXT_INH() may be used in some cases.
 (3) Multiple interrupt nesting management 
 The variable inest is incremented in order to distinguish whether the currently running program is an interrupt handler or a task. If this variable is 1 or above, an interrupt handler is considered to be running, and error reason number 99 ("System call cannot be issued in this state") is returned for waiting systems calls, etc. The variable inest is decremented by the system call EXT_INH(). If inest becomes 0 as a result of decrementing and there is a delayed dispatch request, it is dispatched.
 (4) Handling trouble in the interrupt controller or other hardware
 If, for example, the commonly used 8259A is used as the interrupt controller for the iAPX86 CPU, and if the interrupt request input pulse is too short, interrupt level 7 may be generated even though no ISR bit is set. The present system call can be used to deal with this "incomplete interrupt" problem or other similar hardware problems. 
(3)  Input information: 
 None.
(4)  Output information: 
 None.
(5)  Remarks:
 This system call is issued in the first line of a function defined as an interrupt handler. This system call consists of a #define macro.
(6)  Error information
 None.
C language binding
(1)  Format 
 void	KA_ENT_INH();
(2)  Input information 
 None.
(3)  Output information 
 None
-------------------------------------------------------------------------

Features of the Submitted Program
Kernel type
This kernel runs on a 16-bit or 32-bit single processor in a real memory environment.
Features
The implementation is geared toward ease of maintenance. The kernel is written in C, with its ease of understanding and excellent portability. It would have been possible to use special coding methods to achieve faster execution or to minimize the memory space (for storing data), but this approach was not taken here. In particular, the control block size for objects such as tasks, event flags and semaphores is on the large side and memory efficiency is not all that high. Given the price of memory today, this should not be a problem; ease of maintenance was opted for instead.
Someone looking for memory efficiency and fast execution can choose the (ITRON specification that is part of the same TRON Project.
A readily available environment 
Both the running environment and the compiler are widely used and readily available.
Portability
Portability and maintainability were the main themes adopted in developing COSMOPOLITAN. These features are discussed briefly below.
Porting to other CPUs or compilers
A real-time OS kernel necessarily includes code that is dependent on the CPU being used, but these aspects were kept to a minimum and localized in the file "environ.h". The file that comes with the kernel as submitted is for the iAPX86 CPU and Borland C++ Version 3.00 or Borland Turbo C++ VERSION 4.0; however, the kernel can be ported to another CPU or compiler by revising this file.
The CPU-dependent code cannot be conformed to the C language standards and by necessity makes use of the extended functions of each compiler. As a result, "environ.h" is specific not only to the CPU but to the compiler as well.
Supported compiler standards
The kernel source supports both a K&R-specification compiler and ANSI C-specification compiler. In the case of the K&R specification, however, it must also be possible to identify structure member names of up to 31 characters in length. Although a prototype declaration cannot be made with the K&R compiler, the interface itself is the same as that of the ANSI C compiler.
Support for the ANSI C-specification compiler results from the definition of a #define macro __STDC__.
Support for two CTRON-specification kernel interface versions
Both the widely distributed Ver. 2.00.00.00 and Ver. 3.00.00.00 of the CTRON kernel interface specifications are supported. Note that since Ver. 2.00.00.00 was intended to maintain backward compatibility with old Extended OS and application programs, it is preferable not to use these functions when new programs are designed. 
By default the #define macro VER_3_00 is defined, supporting Ver. 3.00.00.00.
Source code
The source code avoids special coding, for the sake of readability, maintainability and long life. It is written as utterly standard coding and very conservatively. The number of keywords used is small, which is useful when various tools are used. Every effort was made not to optimize the code to any particular hardware or compiler.
The CTRON-specification kernel interface is upgraded to a new version with relatively low frequency and involving a small amount of changes, so the life of the specification can be expected to be long. Taking advantage of this feature, the implemented source code was likewise designed for long life.
Performance 
Given below are benchmark test results using the benchmark program provided by the Kernel Working Group Secretariat of the CTRON Technical Committee. Modifications made to the benchmark program are detailed in the file "変更箇所.doc".
Test environment 
Processor: Cx486DX2-S 80 MHz
Memory: 640 KB + 15360 KB
Cache: Internal cache valid (8 KB), external cache valid (256 KB)

-------------------------------------------------------------------------
CTRON Kernel Benchmark Measurement Results
These measurements were made using the CTRON Kernel Benchmark program of the Kernel Working Group Secretariat of the CTRON Technical Committee.
For the measured load modules:
Compile switch KR_DEBUG is not designated.
Compile switch AP_DEBUG is not designated.
Compile switch Debug is not designated.

Copyright(c) 1992, 1993, 1995, 1996, 1997 by Hitoshi Inaba.
$Header: KR_MC.Cv  3.3  97/02/06 23:02:30  Exp $
sizeof tcb_t = 132
sizeof ecb_t = 26
sizeof mcb_t = 58
sizeof bcb_t = 16
sizeof pcb_t = 58

result->pre_tsw	=	5 msec
result->ssd_tsw	=	0 msec
result->cre_tsk	=	44 msec
result->sta_tsk	=	17 msec
result->ext_tsk	=	8 msec
result->exd_tsk	=	27 msec
result->sus_tsk	=	8 msec
result->rsm_tsk	=	15 msec
result->wup_tsk	=	18 msec
result->slp_tsk	=	17 msec
result->ter_tsk	=	8 msec
result->del_tsk_dmt	=	27 msec
result->del_tsk_rdy	=	27 msec
result->wai_tsk	=	22 msec
result->can_wup	=	0 msec
result->def_ext	=	0 msec
result->abo_tsk	=	0 msec
result->chg_tsi	=	0 msec
result->chg_tif	=	0 msec
result->get_tsi	=	9 msec
result->get_tif	=	12 msec
result->get_tid	=	5 msec
result->ref_abd	=	0 msec
result->cre_evf	=	42 msec
result->del_evf	=	28 msec
result->set_evf	=	8 msec
result->set_evf_wup	=	21 msec
result->nowai_evf	=	9 msec
result->wai_evf	=	24 msec
result->get_eid	=	9 msec
result->cre_mbx_loc	=	44 msec
result->del_mbx_loc	=	26 msec
result->ref_mbx_loc	=	6 msec
result->snd_msg_loc	=	8 msec
result->rel_msg	=	8 msec
result->get_bid_loc	=	9 msec
result->cre_mbx_mov	=	44 msec
result->del_mbx_mov	=	26 msec
result->ref_mbx_mov	=	6 msec
result->snd_msg_mov	=	54 msec
result->rem_msg	=	49 msec
result->get_bid_mov	=	9 msec
result->dis_int	=	0 msec
result->ena_int	=	0 msec
result->ref_ins	=	0 msec
result->def_inh	=	0 msec
result->ext_inh	=	0 msec
result->set_tim	=	4 msec
result->get_tim	=	4 msec
result->cre_mpl	=	52 msec
result->del_mpl	=	36 msec
result->get_mid	=	0 msec
result->ref_mra	=	0 msec
result->alc_mem	=	16 msec
result->fre_mem	=	14 msec
result->alc_mms	=	17 msec
result->fre_mms	=	13 msec
result->get_mbs	=	0 msec

Evaluation of performance as a system
This evaluation makes use of the "System call mix values for evaluating system performance" by N2P/OHKUBO/(c) CTRON 1995 CTRON TECH.COM.
Switching system model A (call processing)
result->pre_tsw	* 51	=	255 msec
result->cre_tsk	* 3	=	132 msec
result->sta_tsk	* 0	=	0 msec
result->exd_tsk	* 3	=	81 msec
result->ext_tsk	* 0	=	0 msec
result->wup_tsk	* 0	=	0 msec
result->slp_tsk	* 0	=	0 msec
result->snd_msg_mov	* 47	=	2538 msec
result->rem_msg	* 48	=	2352 msec
result->alc_mem	* 28	=	448 msec
result->fre_mem	* 23	=	322 msec
------------------------------------
	Total	=	6128 msec

Switching system model B (additional services)
result->pre_tsw	* 20	=	100 msec
result->cre_tsk	* 0	=	0 msec
result->sta_tsk	* 15	= 	255 msec
result->exd_tsk	* 0	=	0 msec
result->ext_tsk	* 15	=	120 msec
result->wup_tsk	* 5	=	90 msec
result->slp_tsk	* 5	=	85 msec
result->snd_msg_mov	* 0	=	0 msec
result->rem_msg	* 0	=	0 msec
result->alc_mem	* 13	=	208 msec
result->fre_mem	* 13	=	182 msec
------------------------------------
	Total	 =	1040 msec

-------------------------------------------------------------------------
Dhrystone Benchmark results

Dhrystone Benchmark, Version 2.1.1.1 (Language: C) modified for DOS machines 1995.06.18 JAPAN
Program compiled without 'register' attribute
Please give the number of runs through the benchmark: 
Execution starts, 32000 runs through Dhrystone
Execution ends

Final values of the variables used in the benchmark:
Int_Glob:	 5
		should be: 5
Bool_Glob:	1
	   	should be: 1
Ch_1_Glob:	A
	   	should be: A
Ch_2_Glob:	B
	   	should be: B
Arr_1_Glob[8]:	7
	   	should be: 7
Arr_2_Glob[8][7]:	32010
	should be: Number_Of_Runs + 10
Ptr_Glob->
Ptr_Comp:	10962
	should be: (implementation-dependent)
Discr:	0
	   	should be: 0
Enum_Comp:	2
		should be: 2
Int_Comp:	17
		should be: 17
Str_Comp: DHRYSTONE PROGRAM, SOME STRING
	should be: DHRYSTONE PROGRAM, SOME STRING
Next_Ptr_Glob->
Ptr_Comp:	10962
	 should be: (implementation-dependent), same as above
Discr:	0
	   	should be: 0
Enum_Comp:	1
		should be: 1
 Int_Comp:	18
	   	should be: 18
Str_Comp:	DHRYSTONE PROGRAM, SOME STRING
	should be:  DHRYSTONE PROGRAM, SOME STRING
Int_1_Loc: 	 5
	   	should be: 5
Int_2_Loc: 	 13
		should be: 13
Int_3_Loc:	 7
		should be: 7
Enum_Loc:	1
		 should be: 1
Str_1_Loc: 	 DHRYSTONE PROGRAM, 1'ST STRING
	should be: DHRYSTONE PROGRAM, 1'ST STRING
Str_2_Loc:	 DHRYSTONE PROGRAM, 2'ND STRING
	should be: DHRYSTONE PROGRAM, 2'ND STRING

Microseconds for one run through Dhrystone: 	7250.0 
Dhrystones per Second:		 137.9 
```
