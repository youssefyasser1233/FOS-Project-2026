// Sleeping locks

#include "inc/types.h"
#include "inc/x86.h"
#include "inc/memlayout.h"
#include "inc/mmu.h"
#include "inc/environment_definitions.h"
#include "inc/assert.h"
#include "inc/string.h"
#include "sleeplock.h"
#include "channel.h"
#include "../cpu/cpu.h"
#include "../proc/user_environment.h"
#include <kern/cpu/cpu.h>
#include <kern/cpu/sched.h>
#include <kern/proc/user_environment.h>
/************************************************************************************/
//==================================================================================//
//============================== GIVEN FUNCTIONS ===================================//
//==================================================================================//
//TODO: [PROJECT'26.GM#4] BLOCKING - [0] GIVEN FUNCTIONS

void init_sleeplock(struct sleeplock *lk, char *name)
{
	init_channel(&(lk->chan), "sleep lock channel");
	char prefix[30] = "lock of sleeplock - ";
	char guardName[30+NAMELEN];
	strcconcat(prefix, name, guardName);
	init_kspinlock(&(lk->lk), guardName);
	strcpy(lk->name, name);
	lk->locked = 0;
	lk->pid = 0;
}

int holding_sleeplock(struct sleeplock *lk)
{
	int r;
	acquire_kspinlock(&(lk->lk));
	r = lk->locked && (lk->pid == get_cpu_proc()->env_id);
	release_kspinlock(&(lk->lk));
	return r;
}
/************************************************************************************/

//=====================================================================================//
//============================== REQUIRED FUNCTIONS ===================================//
//=====================================================================================//
void acquire_sleeplock(struct sleeplock *lk)
{
	//TODO: [PROJECT'26.GM#4] BLOCKING - [16] SleepLock acquire_sleeplock
	acquire_kspinlock(&lk->lk);

	// if someone has the lock, go to sleep until it is released
	while (lk->locked == 1)
	{
		sleep(&lk->chan, &lk->lk);
	}

	// now the lock is free so take it
	lk->locked = 1;
	lk->pid = get_cpu_proc()->env_id;

	release_kspinlock(&lk->lk);


}

void release_sleeplock(struct sleeplock *lk)
{
	//TODO: [PROJECT'26.GM#4] BLOCKING - [17] SleepLock release_sleeplock
	acquire_kspinlock(&lk->lk);

	struct Env *p = get_cpu_proc();

	// only the process that took the lock can release it
	if (lk->locked == 0 || lk->pid != p->env_id)
	{
		panic("release_sleeplock: lock not held by this process");
	}
	    lk->locked =0;
		lk->pid =0;
acquire_kspinlock(&ProcessQueues.qlock);


		// wake up the processes waiting on this lock
		wakeup_all(&lk->chan);
		release_kspinlock(&ProcessQueues.qlock);
		release_kspinlock(&lk->lk);
}
