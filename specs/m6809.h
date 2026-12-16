extern e_reason_t CRE_TSK(int_t task_nm,void (*pgrm)(),task_attr_t *tsk_a,int work1,int work2,systag_t *tid,error_t *rtn);
extern e_reason_t STA_TSK(systag_t tid,location_t para,int_t size,error_t *rtn);
extern void	  EXT_TSK();
extern void	  EXD_TSK();
extern e_reason_t SUS_TSK(systag_t tid,error_t *rtn);
extern e_reason_t RSM_TSK(systag_t tid,flag_t flag,error_t *rtn);
extern e_reason_t WUP_TSK(systag_t tid,flag_t que,error_t *rtn);
extern e_reason_t SLP_TSK(error_t *rtn);
extern e_reason_t TER_TSK(systag_t tid,int_t abt,error_t *rtn);
extern e_reason_t DEL_TSK(systag_t tid,int_t abt,error_t *rtn);
extern e_reason_t WAI_TSK(int w_t,int_t t_u,error_t *rtn);
extern e_reason_t CAN_WUP(systag_t tid,int_t *wu_c,error_t *rtn);
extern e_reason_t DEF_EXT(void (*pgrm)(),error_t *rtn);
extern void       ABO_TSK(int_t abt);
extern e_reason_t GET_TID(int_t tnm,systag_t *tid,error_t *rtn);
extern e_reason_t REF_ABD(int_t *abt,error_t *rtn);
extern e_reason_t GET_TSI(int_t i_id,int_t i_b_s,inf_block_t *inf_b,error_t *rtn);
extern e_reason_t CHG_TSI(int_t i_id,inf_block_t *inf_b,error_t *rtn);
extern e_reason_t GET_TIF(systag_t tid,int_t i_id,int_t i_b_s,inf_block_t *inf_b,error_t *rtn);
extern e_reason_t CHG_TIF(systag_t tid,int_t i_id,inf_block_t *inf_b,error_t *rtn);
extern e_reason_t CRE_EVF(int_t evf_nm,systag_t *eid,error_t *rtn);
extern e_reason_t DEL_EVF(systag_t eid,error_t *rtn);
extern e_reason_t SET_EVF(systag_t eid,int_t sop,int s_pt,int *p_pt,error_t *rtn);
extern e_reason_t WAI_EVF(systag_t eid,int_t e_at,int w_pt,int t_lm,int *p_pt,error_t *rtn);
extern e_reason_t GET_EID(int_t evf_nm,systag_t *eid,error_t *rtn);
extern e_reason_t CRE_MBX(int_t b_nm,int_t max_m,int_t max_q,int_t b_mod,int_t b_p,int_t b_t,systag_t *bid,error_t *rtn);
extern e_reason_t DEL_MBX(systag_t bid,error_t *rtn);
extern e_reason_t SND_MSG(systag_t bid,int_t ps,location_t mb,error_t *rtn);
extern e_reason_t REL_MSG(systag_t bid,int l_t,int_t *p_s,location_t mb,error_t *rtn);
extern e_reason_t GET_BID(int_t b_nm,systag_t *bid,error_t *rtn);
extern e_reason_t DIS_INT(int_t int_c,error_t *rtn);
extern e_reason_t ENA_INT(int_t int_c,error_t *rtn);
extern e_reason_t REF_IMS(int_t int_c,int_t *int_st,error_t *rtn);
extern e_reason_t DEF_INH(int_t int_c,int_t int_s,void (*prgm)(),error_t *rtn);
extern void       EXT_INH(flag_t ent);
extern e_reason_t GET_TIM(long * day,long *time,error_t *rtn);
extern e_reason_t SET_TIM(long day,long time,error_t *rtn);
extern e_reason_t CRE_MPL(int_t p_nm,int p_sz,int_t p_at,int a_u,systag_t *pid,error_t *rtn);
extern e_reason_t DEL_MPL(systag_t pid,error_t *rtn);
extern e_reason_t GET_MID(int_t p_nm,systag_t *pid,error_t *rtn);
extern e_reason_t REF_MRA(systag_t pid,int *lgst,int *ttl,error_t *rtn);
extern e_reason_t ALC_MEM(int bsz,systag_t pid,int wt,systag_t *blk_id,location_t *blk_adrs,error_t *rtn);
extern e_reason_t FRE_MEM(systag_t blk_id,location_t blk_adrs,error_t *rtn);
extern e_reason_t GET_MBS(systag_t blk_id,location_t blk_adrs,int *bsz,error_t *rtn);
extern void S_PDATA();
extern void S_PDATA1();
extern void S_CRLF();
extern void S_SPACE();
extern void S_OUTCH();
extern char S_INCHA();
extern void S_CHGSTD();
extern void S_SHEX();
extern void S_DHEX();
extern int  S_HEXIN();
extern void S_POKE();
extern char S_PEEK();
/* TASK MANAGEMENT */
#define	E_KT_TSKID 	 1
#define	E_KT_WORK  	 2
#define	E_KT_NOMEM	 3
#define	E_KT_SUS	 6
#define	E_KT_RSM	 8
#define	E_KT_PRG	 11
#define	E_KT_TSKATR	 14
#define	E_KT_STARTD	 15
#define	E_KT_TER	 16
#define	E_KT_DEL	 17
#define	E_KT_NOTSK	 22
#define	E_KT_DMT	 23
#define	E_KT_GETITM	 30
#define	E_KT_CHGITM	 31
#define	E_KT_CHGVAL	 32
#define	E_KT_NAMED	 40
#define	E_KT_EXTRTN	 41
#define	E_KT_TIMUNI	 42
#define	E_KT_RELTIM	 45
#define	E_KT_TMOUT	 50
#define	E_KT_NOABT	 52
#define	E_KT_PARSIZ	 63
#define	E_KT_INFARE	 65
#define	E_KT_INFSIZ	 66
#define	E_KT_INFMEM	 67
#define	E_KT_CTX	 99
#define	E_KT_IMPL	 -1
/* TASK SYNC/COMM. MANAGEMENT  */
#define	E_KS_MBXID	 2
#define	E_KS_DELMBX	 5
#define	E_KS_WAIOBJ	 6
#define	E_KS_NOMEM	 8
#define	E_KS_TIMVAL	 12
#define	E_KS_MSGSIZ	 14
#define	E_KS_EVFID	 16
#define	E_KS_DELEVF	 17
#define	E_KS_WAITSK	 18
#define	E_KS_TMOUT	 21
#define	E_KS_SETOPE	 22
#define	E_KS_NOEVF	 23
#define	E_KS_NOMBX	 25
#define	E_KS_NAMED	 28
#define	E_KS_FORWUP	 50
#define	E_KS_MAXMSG	 61
#define	E_KS_MSGQUE	 62
#define	E_KS_MBXMOD	 66
#define	E_KS_CTX	 99
#define	E_KS_IMPL	 -1
/* INTERRUPT MAMAGEMENT */
#define	E_KI_DISINT	 11
#define	E_KI_ENAINT	 12
#define	E_KI_REFINT	 15
#define	E_KI_DEFINH	 21
#define	E_KI_INH	 22
#define	E_KI_ILCLS	 31
#define	E_KI_IMPL	 -1
/* TIMER MANAGEMENT  */
#define	E_KC_REFTIM	 11
#define	E_KC_SETTIM	 12
#define	E_KC_DATE	 21
#define	E_KC_TIMW	 22
#define	E_KC_IMPL	 -1
/* MEMORY MANAGEMENT  */
#define	E_KM_MEMSIZ	 1
#define	E_KM_NOMEM	 2
#define	E_KM_MPLID	 3
#define	E_KM_BLKID	 4
#define	E_KM_ALCUNI	 5
#define	E_KM_TIMVAL	 7
#define	E_KM_TMOUT	 8
#define	E_KM_LOCATE	 9
#define	E_KM_MPLATR	 12
#define	E_KM_WAITSK	 18
#define	E_KM_NAMED	 22
#define	E_KM_NOMPL	 23
#define	E_KM_FORWUP	 50
#define	E_KM_DELMPL	 67
#define	E_KM_CTX	 99
#define	E_KM_IMPL	 -1 
/* error information */
#define E_KT		1	/* task */
#define	E_KS		2	/* task SYNC & COMM */
#define	E_KI		3	/* interrupt */
#define	E_KC		5	/* timer */
#define	E_KM		6	/* memory */
/* default data */
/* wait time uint */
/* #define	C_TU_MICROSEC	0 */
#define	C_TU_MILLISEC	1
/* #define	C_TU_SECOND	2 */
/* #define	C_TU_MINUTE	3 */
/* #define	C_TU_HOUR	4 */
/* task management */
#define	D_SYSTEM_WORK	0
#define	D_USER_WORK	0
/* event flag */
/* set evf operation */
#define C_SO_OR_A	1
#define C_SO_AND_A	2
#define C_SO_REP_OP_A	3
#define C_XOR_OP_A	4
/* wait evf mode */
#define	C_RESET_A	0
#define	C_NONRESET_A	1
#define	C_ORWAIT_A	0
#define	C_ANDWAIT_A	2
/* memory management */
#define	D_ALLOCATION_UNIT	256
#define	C_SYSTEM_A	0
/* #define	C_TASK_A	1 */
#define	C_NONQUEU_A	0
/* #define	C_QUEU_A	2 */
/* #define	C_PRIORITY_A	4 */
/* #define	C_MPLCOUNT_A	8 */
#define	C_FIRST_A	0
/* #define	C_MPLODP_A	16 */
/* #define	C_NONODP_A	0 */
/* message box */
#define	D_MAX_MESSAGE_SIZE	256
#define	D_MAX_MESSAGE_QUEUE_SIZE	16
#define	D_PRIORITY		0 
