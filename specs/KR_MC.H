/* $Header: KR_MC.Hv  3.2  95/12/11 01:38:40  Exp $ */
/************************************************************************
**                                                                     **
**             ＣＴＲＯＮ仕様カーネル（検定を受けてはいない）          **
**                                                                     **
**                     サブセット単位ヘッダファイル                    **
**                                                                     **
**     サブセット単位                   ［μＣ］サブセット             **
**     仕様 バージョン・リビジョン番号  2.00.00.00  1988年12月20日     **
**                             C-11-01  3.00.00.00  1993年 8月20日     **
**     実装 バージョン・リビジョン番号      （ １行目に明記 ）         **
**                                                                     **
**                     Copyright(c) 1992, 1993, 1995 by INABA Hitoshi  **
************************************************************************/
#ifndef	KR_MC_H
#define	KR_MC_H

#ifdef	__cplusplus
extern	"C" {
#endif

/* マイクロ共通部編 */

/************************************************************************
**                                                                     **
**                                                                     **
**                          １．タスク管理                             **
**                                                                     **
************************************************************************/

/* 型定義 */
typedef	struct	{
	int_t		exec_level;	/* 省略する場合， D_TASK_EXEC_LEVEL を指定 */
	int_t		priority;	/* 省略する場合， D_TASK_PRIORITY を指定 */
	flag_t		child_attr;
	int_t		user_id;
	int_t		group_id;

}	task_attr_t;

typedef	char 		*param_block_t;

#ifdef	__STDC__
typedef	enum	{
	C_TU_MICROSEC		= 0,	/* 未サポート */
	C_TU_MILLISEC		= 1,
	C_TU_SECOND		= 2,
	C_TU_MINUTE		= 3,
	C_TU_HOUR		= 4
}	time_unit_t;
#else	/* #ifdef __STDC__ */
typedef	int_t		time_unit_t;
#define	C_TU_MICROSEC		0	/* 未サポート */
#define	C_TU_MILLISEC		1
#define	C_TU_SECOND		2
#define	C_TU_MINUTE		3
#define	C_TU_HOUR		4
#endif	/* #ifdef __STDC__ */

/* 省略時指定 */
#ifdef	VER_3_00
#define	D_SYSTEM_WORK		0L		/* 拡張ＯＳ作業域のバイト数	*/
#define	D_USER_WORK		256L		/* ユーザ作業域のバイト数	*/
#else	/* Ver.2.00.00.00 */
#define	D_SYSTEM_WORK		0		/* 拡張ＯＳ作業域のバイト数	*/
#define	D_USER_WORK		256		/* ユーザ作業域のバイト数	*/
#endif
#define	D_TASK_EXEC_LEVEL	2		/* タスク実行レベル		*/
#define	D_TASK_PRIORITY		1		/* タスク優先度			*/

#ifdef	__STDC__

/*******************
** ＣＲＥ＿ＴＳＫ **		[ タスク生成 ]
*******************/
#ifdef	VER_3_00
#define	   CRE_TSK(t_n,                 p_n, t_a,s_w,u_w,t_id,r_c) \
	KR_CRE_TSK(t_n,(void (far *)())(p_n),t_a, \
		(long_t)(s_w),(long_t)(u_w),t_id,r_c)
#else	/* Ver.2.00.00.00 */
#define	   CRE_TSK(t_n,                 p_n, t_a,s_w,u_w,t_id,r_c) \
	KR_CRE_TSK(t_n,(void (far *)())(p_n),t_a, \
		(int_t)(s_w),(int_t)(u_w),t_id,r_c)
#endif

e_reason_t 	KR_CRE_TSK(

		int_t		task_name,		/* 省略する場合， NULLI を指定 */
		void		(far *program_name)(),
		task_attr_t 	*task_attr,
#ifdef	VER_3_00
		long_t		system_work,		/* 省略する場合， D_SYSTEM_WORK を指定 */
		long_t		user_work,		/* 省略する場合， D_USER_WORK を指定 */
#else	/* Ver.2.00.00.00 */
		int_t		system_work,		/* 省略する場合， D_SYSTEM_WORK を指定 */
		int_t		user_work,		/* 省略する場合， D_USER_WORK を指定 */
#endif
		systag_t 	*task_id,
		errpt_t		return_code
);

/*******************
** ＳＴＡ＿ＴＳＫ **		[ タスク起動 ]
*******************/
e_reason_t 	STA_TSK(

		systag_t	task_id,
		param_block_t	param_block,
		int_t		param_block_size,	/* 省略する場合， NULLI を指定 */
		errpt_t		return_code
);

/*******************
** ＥＸＴ＿ＴＳＫ **		[ タスク終了 ]
*******************/
void 		EXT_TSK(

);

/*******************
** ＥＸＤ＿ＴＳＫ **		[ タスク削除 ]
*******************/
void 		EXD_TSK(

);

/*******************
** ＳＵＳ＿ＴＳＫ **		[ タスク停止 ]
*******************/
e_reason_t 	SUS_TSK(

		systag_t	task_id,
		errpt_t		return_code
);

/*******************
** ＲＳＭ＿ＴＳＫ **		[ タスク停止解除 ]
*******************/
e_reason_t 	RSM_TSK(

		systag_t	task_id,
		flag_t		force,			/* 省略する場合， NO を指定 */
		errpt_t		return_code
);

/*******************
** ＷＵＰ＿ＴＳＫ **		[ タスク起床 ]
*******************/
e_reason_t 	WUP_TSK(

		systag_t	task_id,		/* 省略する場合， NULLI を指定 */
		flag_t		queue,			/* 省略する場合， NO を指定 */
		errpt_t		return_code
);

/*******************
** ＳＬＰ＿ＴＳＫ **		[ タスク就寝 ]
*******************/
e_reason_t 	SLP_TSK(

		errpt_t		return_code
);

/*******************
** ＴＥＲ＿ＴＳＫ **		[ タスク強制終了 ]
*******************/
e_reason_t 	TER_TSK(

		systag_t	task_id,
		int_t		abort_code,		/* 省略する場合， NULLI を指定 */
		errpt_t		return_code
);

/*******************
** ＤＥＬ＿ＴＳＫ **		[ タスク強制削除 ]
*******************/
e_reason_t 	DEL_TSK(

		systag_t	task_id,
		int_t		abort_code,		/* 省略する場合， NULLI を指定 */
		errpt_t		return_code
);

/*******************
** ＷＡＩ＿ＴＳＫ **		[ タスク遅延起床 ]
*******************/
e_reason_t 	WAI_TSK(

		int_t		time_value,
		time_unit_t	time_unit,
		errpt_t		return_code
);

/*******************
** ＣＡＮ＿ＷＵＰ **		[ タスク起床解除 ]
*******************/
e_reason_t 	CAN_WUP(

		systag_t	task_id,		/* 省略する場合， NULLI を指定 */
		int_t 		*wakeup_count,
		errpt_t		return_code
);

/*******************
** ＤＥＦ＿ＥＸＴ **		[ 終了時処理ルーチン定義 ]
*******************/
#define	   DEF_EXT(                 e_r_n, rc) \
	KR_DEF_EXT((void (far *)())(e_r_n),rc)

e_reason_t 	KR_DEF_EXT(

		void		(far *exit_routine_name)(),
		errpt_t		return_code
);

/*******************
** ＡＢＯ＿ＴＳＫ **		[ タスク異常終了 ]
*******************/
void 		ABO_TSK(

		int_t		abort_code		/* 省略する場合， NULLI を指定 */
);

/*******************
** ＧＥＴ＿ＴＩＤ **		[ タスク識別子取得 ]
*******************/
e_reason_t 	GET_TID(

		int_t		task_name,
		systag_t 	*task_id,
		errpt_t		return_code
);

/*******************
** ＲＥＦ＿ＡＢＤ **		[ 異常終了コードの参照 ]
*******************/
e_reason_t 	REF_ABD(

		int_t 		*abort_code,
		errpt_t		return_code
);

/* 型定義 */
typedef	struct	{		/* information block pointer */
	systag_t	tskid;
	int_t		exlvl;
	int_t		prior;
	long_t		cputime;
	long_t		memamnt;
	systag_t	patskid;
	systag_t	chtskid[1];
	char		*eosca;
	char		*usrwork;
	int_t		tskst;
	int_t		usrid;
	int_t		grpid;
	char		*pmtra;
	int_t		pmtrsz;
	long_t		chtskno;
	long_t		eoscasz;
	long_t		usrwksz;
	long_t		pgfcnt;
	long_t		riocnt;

}	tskinf_all_t;

typedef	union	{
	tskinf_all_t	tskinf_all;	/* inf_id=0  */
	systag_t	tskid;		/* inf_id=1  */
	int_t		exlvl;		/* inf_id=2  */
	int_t		prior;		/* inf_id=3  */
	long_t		cputime;	/* inf_id=4  */
	long_t		memamnt;	/* inf_id=5  */
	systag_t	patskid;	/* inf_id=6  */
	systag_t	chtskid[1];	/* inf_id=7  */
	char		*eosca;		/* inf_id=8  */
	char		*usrwork;	/* inf_id=9  */
	int_t		tskst;		/* inf_id=10 */
	int_t		usrid;		/* inf_id=11 */
	int_t		grpid;		/* inf_id=12 */
	char		*pmtra;		/* inf_id=13 */
	int_t		pmtrsz;		/* inf_id=14 */
	long_t		chtskno;	/* inf_id=15 */
	long_t		eoscasz;	/* inf_id=16 */
	long_t		usrwksz;	/* inf_id=17 */
	long_t		pgfcnt;		/* inf_id=18 */
	long_t		riocnt;		/* inf_id=19 */

}	tskinf_block_t;

/* Ver.2.00.00.00 */
typedef	tskinf_block_t 		*inf_block_t;

#ifdef	__STDC__
typedef	enum	{
	C_TI_TASK_INFORMATION		= 0,
	C_TI_TASK_ID			= 1,
	C_TI_EXEC_LEVEL			= 2,
	C_TI_PRIORITY			= 3,
	C_TI_TASK_USED_CPU_TIME		= 4,
	C_TI_TASK_USED_MEMORY_SIZE	= 5,
	C_TI_PARENT_TASK_ID		= 6,
	C_TI_CHILD_TASK_ID		= 7,
	C_TI_SYSTEM_WORK_ADDRESS	= 8,
	C_TI_USER_WORK_ADDRESS		= 9,
	C_TI_TASK_STATUS		= 10,
	C_TI_USER_ID			= 11,
	C_TI_GROUP_ID			= 12,
	C_TI_PARAMETER_BLOCK		= 13,
	C_TI_PARAMETER_BLOCK_SIZE	= 14,
	C_TI_CHILD_TASK_NUMBER		= 15,
	C_TI_SYSTEM_WORK_SIZE		= 16,
	C_TI_USER_WORK_SIZE		= 17,
	C_TI_PAGE_FAULT			= 18,		/* 未サポート */
	C_TI_ROLL_IO			= 19		/* 未サポート */

}	task_inf_id_t;
#else	/* #ifdef __STDC__ */
typedef	int_t		task_inf_id_t;
#define	C_TI_TASK_INFORMATION		0
#define	C_TI_TASK_ID			1
#define	C_TI_EXEC_LEVEL			2
#define	C_TI_PRIORITY			3
#define	C_TI_TASK_USED_CPU_TIME		4
#define	C_TI_TASK_USED_MEMORY_SIZE	5
#define	C_TI_PARENT_TASK_ID		6
#define	C_TI_CHILD_TASK_ID		7
#define	C_TI_SYSTEM_WORK_ADDRESS	8
#define	C_TI_USER_WORK_ADDRESS		9
#define	C_TI_TASK_STATUS		10
#define	C_TI_USER_ID			11
#define	C_TI_GROUP_ID			12
#define	C_TI_PARAMETER_BLOCK		13
#define	C_TI_PARAMETER_BLOCK_SIZE	14
#define	C_TI_CHILD_TASK_NUMBER		15
#define	C_TI_SYSTEM_WORK_SIZE		16
#define	C_TI_USER_WORK_SIZE		17
#define	C_TI_PAGE_FAULT			18		/* 未サポート */
#define	C_TI_ROLL_IO			19		/* 未サポート */
#endif	/* #ifdef _STDC__ */

/*******************
** ＧＥＴ＿ＴＳＩ **		[ 自タスク情報取得 ]
*******************/
e_reason_t 	GET_TSI(

		task_inf_id_t	inf_id,
		int_t		chtsk_inf_block_size,
#ifdef	VER_3_00
		tskinf_block_t 	*inf_block,
#else	/* Ver.2.00.00.00 */
		inf_block_t 	inf_block,
#endif
		errpt_t		return_code
);

/*******************
** ＣＨＧ＿ＴＳＩ **		[ 自タスク情報変更 ]
*******************/
e_reason_t 	CHG_TSI(

		task_inf_id_t	inf_id,
		int_t		inf_block,
		errpt_t		return_code
);

/*******************
** ＧＥＴ＿ＴＩＦ **		[ 他タスク情報取得 ]
*******************/
e_reason_t 	GET_TIF(

		systag_t	task_id,
		task_inf_id_t	inf_id,
		int_t		chtsk_inf_block_size,
#ifdef	VER_3_00
		tskinf_block_t 	*inf_block,
#else	/* Ver.2.00.00.00 */
		inf_block_t 	inf_block,
#endif
		errpt_t		return_code
);

/*******************
** ＣＨＧ＿ＴＩＦ **		[ 他タスク情報変更 ]
*******************/
e_reason_t 	CHG_TIF(

		systag_t	task_id,
		task_inf_id_t	inf_id,
		int_t		inf_block,
		errpt_t		return_code
);

#else	/* #ifdef __STDC__ */

#define		CRE_TSK		KR_CRE_TSK
e_reason_t 	KR_CRE_TSK();
e_reason_t 	STA_TSK();
void 		EXT_TSK();
void 		EXD_TSK();
e_reason_t 	SUS_TSK();
e_reason_t 	RSM_TSK();
e_reason_t 	WUP_TSK();
e_reason_t 	SLP_TSK();
e_reason_t 	TER_TSK();
e_reason_t 	DEL_TSK();
e_reason_t 	WAI_TSK();
e_reason_t 	CAN_WUP();
#define		DEF_EXT		KR_DEF_EXT
e_reason_t 	KR_DEF_EXT();
void 		ABO_TSK();
e_reason_t 	GET_TID();
e_reason_t 	REF_ABD();
e_reason_t 	GET_TSI();
e_reason_t 	CHG_TSI();
e_reason_t 	GET_TIF();
e_reason_t 	CHG_TIF();

#endif	/* #ifdef __STDC__ */

#define	E_KT			1	/* エラークラス番号 */

#define	E_KT_TSKID		1	/* タスク識別子の誤り */
#define	E_KT_WORK		2	/* 作業域指定誤り */
#define	E_KT_NOMEM		3	/* メモリ不足 */
#define	E_KT_SUS		6	/* タスクを停止できない */
#define	E_KT_RSM		8	/* タスクの停止を解除できない */
#define	E_KT_PRG		11	/* プログラム指定誤り */
#define	E_KT_TSKATR		14	/* タスク属性指定誤り */
#define	E_KT_STARTD		15	/* タスクは既に起動済みである */
#define	E_KT_TER		16	/* タスクを終了できない */
#define	E_KT_DEL		17	/* タスクを削除できない */
#define	E_KT_NOCYC		20	/* タスクは周期起動あるいは周期起床登録をされていない */
#define	E_KT_CYCVAL		21	/* 周期の誤り */
#define	E_KT_NOTSK		22	/* 指定されたタスクがまだ生成されていない */
#define	E_KT_DMT		23	/* タスクがDormant状態である */
#define	E_KT_GETITM		30	/* 取得情報項目の誤り */
#define	E_KT_CHGITM		31	/* 変更情報項目の誤り */
#define	E_KT_CHGVAL		32	/* 変更情報値の誤り */
#define	E_KT_NAMED		40	/* 指定された名称は既に定義されている */
#define	E_KT_EXTRTN		41	/* 終了時処理ルーチン指定誤り */
#define	E_KT_TIMUNI		42	/* 時間単位指定誤り */
#define	E_KT_ABSTIM		44	/* 指定時刻誤り */
#define	E_KT_RELTIM		45	/* 時間指定誤り */
#define	E_KT_WUPCNT		46	/* 起床回数誤り */
#define	E_KT_TMOUT		50	/* タイムアウト発生 */
#define	E_KT_NOABT		52	/* abort_codeなし */
#define	E_KT_PARSIZ		63	/* パラメータブロックサイズ指定誤り */
#define	E_KT_REG		64	/* 二重登録 */
#define	E_KT_INFARE		65	/* 取得情報格納域指定誤り */
#define	E_KT_INFSIZ		66	/* 取得情報格納域サイズ指定誤り */
#define	E_KT_INFMEM		67	/* 取得情報格納域不足 */
#define	E_KT_CTX		99	/* 発行条件違反 */
#define	E_KT_IMPL		(-1)	/* インプリメント依存エラー */



/************************************************************************
**                                                                     **
**                                                                     **
**                        ２．タスク間同期通信                         **
**                                                                     **
************************************************************************/

#ifdef	__STDC__

/*******************
** ＣＲＥ＿ＥＶＦ **		[ イベントフラグ生成 ]
*******************/
e_reason_t 	CRE_EVF(

		int_t		eventflag_name,		/* 省略する場合， NULLI を指定 */
		systag_t 	*eventflag_id,
		errpt_t		return_code
);

/*******************
** ＤＥＬ＿ＥＶＦ **		[ イベントフラグ削除 ]
*******************/
e_reason_t 	DEL_EVF(

		systag_t	eventflag_id,
		errpt_t		return_code
);

/* 型定義 */
/* (set_operation設定に使用) */
#ifdef	__STDC__
typedef	enum	{
	C_SO_OR		= 1,	/* OR_operation */
	C_SO_AND	= 2,	/* AND_operation */
	C_SO_REPLACE	= 3,	/* REPLACE operation */
	C_SO_XOR	= 4	/* Exclusive OR */

}	set_operation_t;
#else
typedef	int_t		set_operation_t;
#define	C_SO_OR		1	/* OR_operation */
#define	C_SO_AND	2	/* AND_operation */
#define	C_SO_REPLACE	3	/* REPLACE_operation */
#define	C_SO_XOR	4	/* Exclusive OR */
#endif

/*******************
** ＳＥＴ＿ＥＶＦ **		[ イベントフラグセット ]
*******************/
e_reason_t 	SET_EVF(

		systag_t	eventflag_id,
#ifdef	VER_3_00
		set_operation_t	set_operation,
#else	/* Ver.2.00.00.00 */
		int_t		set_operation,
#endif
		long_t		set_pattern,
		long_t 		*previous_pattern,
		errpt_t		return_code
);

/* 属性値定義（eventflag_attribute設定に使用） */
#define	C_RESET_A	0	/* 待ち条件成立後、フラグをクリアする */
#define	C_NONRESET_A	1	/* 待ち条件成立後、フラグをクリアしない */
#define	C_ORWAIT_A	0	/* 指定されたいずれかのビットがＯＮで条件成立 */
#define	C_ANDWAIT_A	2	/* 指定されたすべてのビットがＯＮで条件成立 */

/*******************
** ＷＡＩ＿ＥＶＦ **		[ イベント待ち ]
*******************/
e_reason_t 	WAI_EVF(

		systag_t	eventflag_id,
		int_t		eventflag_attribute,	/* 省略する場合， NULLI を指定 */
		long_t		wait_bit_pattern,
		long_t		time_limit,		/* 省略する場合， NOLIMIT を指定 */
		long_t 		*present_state,
		errpt_t		return_code
);

/*******************
** ＧＥＴ＿ＥＩＤ **		[ イベントフラグ識別子取得 ]
*******************/
e_reason_t 	GET_EID(

		int_t		eventflag_name,
		systag_t 	*eventflag_id,
		errpt_t		return_code
);

/* 型定義 */
typedef	char 	*message_block_address_t;

/* 省略時指定 */
#define	D_MAX_MESSAGE_SIZE	256		/* 最大メッセージサイズ		*/
#define	D_MESSAGE_QUEUE_SIZE	16		/* メッセージキューのサイズ	*/
#define	D_PRIORITY		1		/* メッセージボックスの優先度	*/

/*******************
** ＣＲＥ＿ＭＢＸ **		[ メッセージボックス生成 ]
*******************/
e_reason_t 	CRE_MBX(

		int_t		box_name,		/* 省略する場合， NULLI を指定 */
		int_t		max_message_size,	/* 省略する場合， D_MAX_MESSAGE_SIZE を指定 */
		int_t		message_queue_size,	/* 省略する場合， D_MESSAGE_QUEUE_SIZE を指定 */
		flag_t		mode,			/* 省略する場合， OFF を指定 */
		int_t		priority,		/* 省略する場合， D_PRIORITY を指定 */
		flag_t		task_queue,		/* 省略する場合， NO を指定 */
		systag_t 	*box_id,
		errpt_t		return_code
);

/*******************
** ＤＥＬ＿ＭＢＸ **		[ メッセージボックス削除 ]
*******************/
e_reason_t 	DEL_MBX(

		systag_t	box_id,
		errpt_t		return_code
);

/*******************
** ＳＮＤ＿ＭＳＧ **		[ メッセージ送信 ]
*******************/
e_reason_t 	SND_MSG(

		systag_t	box_id,
		int_t		message_size,
		message_block_address_t	message_block_address,
		errpt_t		return_code
);

/*******************
** ＲＥＭ＿ＭＳＧ **		[ メッセージ受信（ムーブモード） ]
*******************/
e_reason_t 	REM_MSG(

		systag_t	box_id,
		int_t		message_block_size,
		message_block_address_t	message_block_address,
		long_t		time_limit,		/* 省略する場合， NOLIMIT を指定 */
		int_t 		*message_size,
		errpt_t		return_code
);

/*******************
** ＲＥＬ＿ＭＳＧ **		[ メッセージ受信（ロケートモード） ]
*******************/
e_reason_t 	REL_MSG(

		systag_t	box_id,
		long_t		time_limit,		/* 省略する場合， NOLIMIT を指定 */
		int_t 		*message_size,
		message_block_address_t *message_block_address,
		errpt_t		return_code
);

/*******************
** ＲＥＦ＿ＭＢＸ **		[ メッセージボックス参照 ]
*******************/
e_reason_t 	REF_MBX(

		systag_t	box_id,
		flag_t 		*waiting_task_flag,
		int_t 		*count,
		flag_t 		*mode,
		errpt_t		return_code
);

/*******************
** ＧＥＴ＿ＢＩＤ **		[ メッセージボックス識別子取得 ]
*******************/
e_reason_t 	GET_BID(

		int_t		box_name,
		systag_t 	*box_id,
		errpt_t		return_code
);

#else	/* #ifdef __STDC__ */

e_reason_t 	CRE_EVF();
e_reason_t 	DEL_EVF();
e_reason_t 	SET_EVF();
e_reason_t 	WAI_EVF();
e_reason_t 	GET_EID();
e_reason_t 	CRE_MBX();
e_reason_t 	DEL_MBX();
e_reason_t 	SND_MSG();
e_reason_t 	REM_MSG();
e_reason_t 	REL_MSG();
e_reason_t 	REF_MBX();
e_reason_t 	GET_BID();

#endif	/* #ifdef __STDC__ */

#define	E_KS			2	/* エラークラス番号 */

#define	E_KS_SEMID		1	/* セマフォ識別子の誤り */
#define	E_KS_MBXID		2	/* メッセージボックス識別子の誤り */
#define	E_KS_DELSEM		3	/* Waiting中にDELETE_SEMAPHOREが実行された */
#define	E_KS_INIVAL		4	/* 初期値の誤り */
#define	E_KS_DELMBX		5	/* Waiting中にDELETE_MESSAGE_BOXが実行された */
#define	E_KS_WAIOBJ		6	/* 未受信メッセージまたは、受信待ちタスクが存在 */
#define	E_KS_NOMEM		8	/* メモリ不足 */
#define	E_KS_ARESIZ		11	/* メッセージ受信用領域のサイズ不足 */
#define	E_KS_TIMVAL		12	/* タイムアウト時間指定誤り */
#define	E_KS_COUNT		13	/* カウンタ値の誤り */
#define	E_KS_MSGSIZ		14	/* メッセージあるいはメッセージ */
					/* ブロックサイズの指定誤り */
#define	E_KS_MSGLOC		15	/* メッセージロケーション情報の指定誤り */
#define	E_KS_EVFID		16	/* イベントフラグ識別子の誤り */
#define	E_KS_DELEVF		17	/* Waiting中にDELETE_EVENTFLAGが実行された */
#define	E_KS_WAITSK		18	/* Waiting状態のタスクが存在 */
#define	E_KS_INIOVR		19	/* 初期値オーバフロー */
#define	E_KS_TMOUT		21	/* タイムアウト発生 */
#define	E_KS_SETOPE		22	/* set_operationの指定誤り */
#define	E_KS_NOEVF		23	/* 指定されたイベントフラグがまだ生成されていない */
#define	E_KS_NOSEM		24	/* 指定されたセマフォがまだ生成されていない */
#define	E_KS_NOMBX		25	/* 指定されたメッセージボックスがまだ生成されていない */
#define	E_KS_WAICOM		26	/* 待ち条件指定誤り */
#define	E_KS_NAMED		28	/* 指定された名称は既に使用されている */
#define	E_KS_TSKID		30	/* 相手タスク識別子の誤り */
#define	E_KS_TSKSTA		31	/* 相手タスク状態が不適当 */
#define	E_KS_ENTID		32	/* エントリ識別子の誤り */
#define	E_KS_NORDV		33	/* 現在ランデブー中でない */
#define	E_KS_ENTLST		34	/* エントリリストの先頭アドレス、長さの指定誤り */
#define	E_KS_MPLATR		35	/* メモリプールの属性誤り */
#define	E_KS_MPLID		36	/* メモリプールＩＤの指定誤り */
#define	E_KS_RTNFAIL		38	/* メッセージ返送失敗 */
#define	E_KS_SRRID		41	/* シリアリリユーザブル資源の識別子の誤り */
#define	E_KS_GETSRR		42	/* シリアリリユーザブル資源の確保失敗 */
#define	E_KS_NOSRR		43	/* まだ指定されたシリアリリユーザ */
					/* ブル資源が生成されていない */
#define	E_KS_SRRTSK		44	/* シリアリリユーザブル資源を占有 */
					/* しているタスクが存在 */
#define	E_KS_NOLCK		45	/* シリアリリユーザブル資源が占有されていない */
#define	E_KS_FORWUP		50	/* 強制起床 */
#define	E_KS_MAXMSG		61	/* 最大メッセージサイズ指定誤り */
#define	E_KS_MSGQUE		62	/* メッセージキューサイズ指定誤り */
#define	E_KS_PRI		63	/* 優先度指定誤り */
#define	E_KS_ARYADR		64	/* アレイアドレス指定誤り */
#define	E_KS_ARYSIZ		65	/* アレイサイズ指定誤り */
#define	E_KS_MBXMOD		66	/* メッセージボックスのモードと */
					/* システムコールが不一致 */
#define	E_KS_ARYMBX		68	/* アレイに属性の異なるメッセージ */
					/* ボックスが定義された */
#define	E_KS_CTX		99	/* 発行条件違反 */
#define	E_KS_IMPL		(-1)	/* インプリメント依存エラー */



/************************************************************************
**                                                                     **
**                                                                     **
**                          ３．割込み管理                             **
**                                                                     **
************************************************************************/



/* 省略時指定 */
#define	D_INTERRUPT_MASK_PATTERN	(-1)

#ifdef	__STDC__

/*******************
** ＤＩＳ＿ＩＮＴ **		[ 割込み禁止 ]
*******************/
e_reason_t 	DIS_INT(

		int_t		interrupts_class,	/* 省略する場合， NULLI を指定 */
		errpt_t		return_code
);

/*******************
** ＥＮＡ＿ＩＮＴ **		[ 割込み禁止解除 ]
*******************/
e_reason_t 	ENA_INT(

		int_t		interrupts_class,	/* 省略する場合， NULLI を指定 */
		errpt_t		return_code
);

/*******************
** ＲＥＦ＿ＩＮＳ **		[ 割込み禁止状態参照 ]
*******************/
e_reason_t 	REF_INS(

		int_t		interrupts_class,
		flag_t 		*status,
		errpt_t		return_code
);

/*******************
** ＤＥＦ＿ＩＮＨ **		[ 割込みハンドラ定義 ]
*******************/
#define	   DEF_INH(i_c,i_s,                           h_e, r_c) \
	KR_DEF_INH(i_c,i_s,(void interrupt (far *)())(h_e),r_c)

e_reason_t 	KR_DEF_INH(

		int_t		interrupts_class,
		int_t		interrupt_source,
		void interrupt	(far *handler_entry)(),
		errpt_t		return_code
);

#ifndef	EXT_INH
/*******************
** ＥＸＴ＿ＩＮＨ **		[ 割込みハンドラからの復帰 ]
*******************/
void 		EXT_INH(

#ifdef	VER_3_00
		flag_t		return_entry
#else	/* Ver.2.00.00.00 */
		int_t		return_entry
#endif
);
#endif	/* #ifndef EXT_INH */

#else	/* #ifdef __STDC__ */

e_reason_t 		DIS_INT();
e_reason_t 		ENA_INT();
e_reason_t 		REF_INS();
#define			DEF_INH		KR_DEF_INH
e_reason_t 		KR_DEF_INH();
#ifndef	EXT_INH
void 			EXT_INH();
#endif

#endif	/* #ifdef __STDC__ */

#define	E_KI			3	/* エラークラス番号 */

#define	E_KI_DISINT		11	/* 割込み禁止不可 */
#define	E_KI_ENAINT		12	/* 割込み禁止解除不可 */
#define	E_KI_SETINM		13	/* 割込みマスク不可 */
#define	E_KI_RSTINM		14	/* 割込みマスク解除不可 */
#define	E_KI_REFINT		15	/* 参照不可 */
#define	E_KI_DEFINH		21	/* 割込みハンドラ定義不可 */
#define	E_KI_INH		22	/* 割込みハンドラ指定誤り */
#define	E_KI_RASINT		24	/* 割込みハンドラ起動不可 */
#define	E_KI_ILCLS		31	/* 未定義割込み群 */
#define	E_KI_ILSRC		32	/* 未定義割込み原因 */
#define	E_KI_IMPL		(-1)	/* インプリメント依存エラー */



/************************************************************************
**                                                                     **
**                                                                     **
**                           ５．時計管理                              **
**                                                                     **
************************************************************************/



#define	D_UNCHANGE		(-1L)

#ifdef	__STDC__

/*******************
** ＧＥＴ＿ＴＩＭ **		[ 時刻取得 ]
*******************/
e_reason_t 	GET_TIM(

		long_t 		*day_value,
		long_t 		*time_value,
		errpt_t		return_code
);

/*******************
** ＳＥＴ＿ＴＩＭ **		[ 時刻設定 ]
*******************/
e_reason_t 	SET_TIM(

		long_t		day_value,		/* 省略する場合， D_UNCHANGE を指定 */
		long_t		time_value,
		errpt_t		return_code
);

#else	/* #ifdef __STDC__ */

e_reason_t 	GET_TIM();
e_reason_t 	SET_TIM();

#endif	/* #ifdef __STDC__ */

#define	E_KC			5	/* エラークラス番号 */

#define	E_KC_REFTIM		11	/* 時刻参照不可 */
#define	E_KC_SETTIM		12	/* 日付時刻設定不可 */
#define	E_KC_DATE		21	/* 指定日付誤り */
#define	E_KC_TIME		22	/* 指定時刻誤り */
#define	E_KC_IMPL		(-1)	/* インプリメント依存エラー */



/************************************************************************
**                                                                     **
**                                                                     **
**                          ６．メモリ管理                             **
**                                                                     **
************************************************************************/

/* 省略時指定 */
#define	D_ALLOCATION_UNIT	16	/* メモリブロック割り当て単位	*/

/* 属性値定義（pool_attribute設定に使用） */
#ifdef	VER_3_00
#define	C_SYSTEM_A		0L	/*             システム空間 */
#define	C_TASK_A		1L	/*             タスク固有空間 */
#define	C_NONQUEUE_A		0L	/*             キューイングなし */
#define	C_QUEUE_A		2L	/*             キューイングあり */
#define	C_FIFO_A		0L	/*             ＦＩＦＯ */
#define	C_PRIORITY_A		4L	/*             実行レベル・実行優先度 */
#define	C_FIRST_A		0L	/*             要求量は優先に無関係 */
#define	C_MPLCOUNT_A		8L	/*             要求量の少ないほうを優先 */
#define	C_NONODP_A		0L	/* 未サポート  ＯＤＰ不可 */
#define	C_MPLODP_A		16L	/* 未サポート  ＯＤＰ可 */
#define	C_VARIABLE_A		0L	/*             メモリブロックサイズ可変 */
#define	C_FIX_A			32L	/*             メモリブロックサイズ固定 */
#else	/* Ver.2.00.00.00 */
#define	C_SYSTEM_A		0	/*             システム空間 */
#define	C_TASK_A		1	/*             タスク固有空間 */
#define	C_NONQUEUE_A		0	/*             キューイングなし */
#define	C_QUEUE_A		2	/*             キューイングあり */
#define	C_FIFO_A		0	/*             ＦＩＦＯ */
#define	C_PRIORITY_A		4	/*             実行レベル・実行優先度 */
#define	C_FIRST_A		0	/*             要求量は優先に無関係 */
#define	C_MPLCOUNT_A		8	/*             要求量の少ないほうを優先 */
#define	C_NONODP_A		0	/* 未サポート  ＯＤＰ不可 */
#define	C_MPLODP_A		16	/* 未サポート  ＯＤＰ可 */
#define	C_VARIABLE_A		0	/*             メモリブロックサイズ可変 */
#define	C_FIX_A			32	/*             メモリブロックサイズ固定 */
#endif
#define	C_SCATTER_A		0L	/* 未サポート  物理空間での連続性を保証しない */
#define	C_CONTINUE_A		65536L	/* 未サポート  物理空間での連続性を保証する */

#ifdef	__STDC__

/*******************
** ＣＲＥ＿ＭＰＬ **		[ メモリプールの生成 ]
*******************/
e_reason_t 	CRE_MPL(

		int_t		pool_name,		/* 省略する場合， NULLI を指定 */
		long_t		pool_size,
#ifdef	VER_3_00
		long_t		pool_attribute,		/* 省略する場合， NULLI を指定 */
#else	/* Ver.2.00.00.00 */
		int_t		pool_attribute,		/* 省略する場合， NULLI を指定 */
#endif
		int_t		allocation_unit,	/* 省略する場合， D_ALLOCATION_UNIT を指定 */
		systag_t 	*pool_id,
		errpt_t		return_code
);

/*******************
** ＤＥＬ＿ＭＰＬ **		[ メモリプールの強制削除 ]
*******************/
e_reason_t 	DEL_MPL(

		systag_t	pool_id,
		errpt_t		return_code
);

/*******************
** ＧＥＴ＿ＭＩＤ **		[ メモリプール識別子取得 ]
*******************/
e_reason_t 	GET_MID(

		int_t		pool_name,
		systag_t 	*pool_id,
		errpt_t		return_code
);

/*******************
** ＲＥＦ＿ＭＲＡ **		[ 空きメモリ量の参照 ]
*******************/
e_reason_t 	REF_MRA(

		systag_t	pool_id,		/* 省略する場合， NULLI を指定 */
		long_t 		*largest,
		long_t 		*total,
		errpt_t		return_code
);

/* 型定義 */
typedef	char 	*location_t;

/*******************
** ＡＬＣ＿ＭＥＭ **		[ メモリブロックの確保 ]
*******************/
e_reason_t 	ALC_MEM(

		long_t		block_size,
		systag_t	pool_id,
		long_t		time_limit,		/* 省略する場合， NOLIMIT を指定 */
#ifdef	VER_3_00
		tsktag_t 	*block_id,
#else	/* Ver.2.00.00.00 */
		systag_t 	*block_id,
#endif
		location_t 	*location,
		errpt_t		return_code
);

/*******************
** ＦＲＥ＿ＭＥＭ **		[ メモリブロックの解放 ]
*******************/
e_reason_t 	FRE_MEM(

#ifdef	VER_3_00
		tsktag_t	block_id,
#else	/* Ver.2.00.00.00 */
		systag_t	block_id,
#endif
		location_t	location,
		errpt_t		return_code
);

/*******************
** ＡＬＣ＿ＭＭＳ **		[ メモリブロック（共通域）の確保 ]
*******************/
e_reason_t 	ALC_MMS(

		int_t		block_name,		/* 省略する場合， NULLI を指定 */
		long_t		block_size,
		systag_t	pool_id,
		long_t		time_limit,		/* 省略する場合， NOLIMIT を指定 */
		systag_t 	*block_id,
		location_t 	*location,
		errpt_t		return_code
);

/*******************
** ＦＲＥ＿ＭＭＳ **		[ メモリブロック（共通域）の解放 ]
*******************/
e_reason_t 	FRE_MMS(

		systag_t	block_id,
		location_t	location,
		errpt_t		return_code
);

/*******************
** ＧＥＴ＿ＭＢＳ **		[ ブロックサイズ取得 ]
*******************/
e_reason_t 	GET_MBS(

		systag_t	block_id,
		location_t	location,
		long_t 		*block_size,
		errpt_t		return_code
);

#else	/* #ifdef __STDC__ */

e_reason_t 	CRE_MPL();
e_reason_t 	DEL_MPL();
e_reason_t 	GET_MID();
e_reason_t 	REF_MRA();
e_reason_t 	ALC_MEM();
e_reason_t 	FRE_MEM();
e_reason_t 	ALC_MMS();
e_reason_t 	FRE_MMS();
e_reason_t 	GET_MBS();

#endif	/* #ifdef __STDC__ */

#define	E_KM			6	/* エラークラス番号 */

#define	E_KM_MEMSIZ		1	/* 指定誤り（サイズ） */
#define	E_KM_NOMEM		2	/* メモリ不足 */
#define	E_KM_MPLID		3	/* 指定誤り（プールＩＤ） */
#define	E_KM_BLKID		4	/* 指定誤り（ブロックＩＤ） */
#define	E_KM_ALCUNI		5	/* 指定誤り（割当単位） */
#define	E_KM_TIMVAL		7	/* タイムアウト時間指定誤り */
#define	E_KM_TMOUT		8	/* タイムアウト発生 */
#define	E_KM_LOCATE		9	/* メモリロケーション指定誤り */
#define	E_KM_INFITM		10	/* 要求情報指定誤り */
#define	E_KM_INFARE		11	/* 情報格納域指定誤り */
#define	E_KM_MPLATR		12	/* 指定誤り（プール属性） */
#define	E_KM_WAITSK		18	/* Waiting状態のタスクが存在 */
#define	E_KM_NAMED		22	/* 指定名称は既に指定されている */
#define	E_KM_NOMPL		23	/* 指定されたメモリプールがまだ生成されていない */
#define	E_KM_NOBLK		24	/* 指定されたメモリブロックがまだ確保されていない */
#define	E_KM_FORWUP		50	/* 強制起床 */
#define	E_KM_DELMPL		67	/* メモリプール強制削除 */
#define	E_KM_CTX		99	/* 発行条件違反 */
#define	E_KM_IMPL		(-1)	/* インプリメント依存エラー */



/************************************************************************
**                                                                     **
**                                                                     **
**                  アーキテクチャ依存インタフェース                   **
**                                                                     **
************************************************************************/



/*{  カーネル再初期化  }*/

typedef	struct	{

	/* メモリマップに依存 */
		char 		*D_POOL_TOP;
		long_t		D_POOL_SIZE;

	/* システムクロックに関する設定 */
		int_t		D_SYSCLK_INTCLS;
		int_t		D_SYSCLK_CYCLE;

	/* ＣＯＳＭＯＰＯＬＩＴＡＮで追加のＳＧ値 */
		int_t		D_MAX_PRIORITY;

	/* システムタイマ値 */
		long_t		day_value;
		long_t		time_value;

	/* ルートタスク生成のためのパラメータ */
		int_t		task_name;
		void		(far *program_name)();
		task_attr_t 	*task_attr;
		long_t		system_work;		/* 省略する場合， D_SYSTEM_WORK を指定 */
		long_t		user_work;		/* 省略する場合， D_USER_WORK を指定 */
		systag_t 	*task_id;

	/* ルートタスク起動のためのパラメータ */
		param_block_t	param_block;
		int_t		param_block_size;	/* 省略する場合， NULLI を指定 */
		errpt_t		return_code;

}		sg_t;



#ifdef	__STDC__

e_reason_t 	KA_INI_SYS(

		sg_t 		*sg
);

e_reason_t 	KA_STA_SYS(

);

#else	/* #ifdef __STDC__ */

e_reason_t 	KA_INI_SYS();
e_reason_t 	KA_STA_SYS();

#endif	/* #ifdef __STDC__ */



#ifdef	__cplusplus
	}
#endif

#endif	/* #ifndef KR_MC_H */
/************************************************************************
**                      ヘッダファイル     おわり                      **
************************************************************************/
