/*
 * channel.c
 *
 *  Created on: Sep 22, 2024
 *      Author: HP
 */
#include "channel.h"
#include <kern/proc/user_environment.h>
#include <kern/cpu/sched.h>
#include <kern/cpu/cpu.h>
#include <inc/string.h>
#include <inc/disk.h>

/************************************************************************************/
//==================================================================================//
//============================== GIVEN FUNCTIONS ===================================//
//==================================================================================//
//TODO: [PROJECT'26.GM#4] BLOCKING - [0] GIVEN FUNCTIONS
//===============================
// 1) INITIALIZE THE CHANNEL:
//===============================
// initialize its lock & queue
void init_channel(struct Channel *chan, char *name)
{
	strcpy(chan->name, name);
	init_queue(&(chan->queue));
}
/************************************************************************************/

//=====================================================================================//
//============================== REQUIRED FUNCTIONS ===================================//
//=====================================================================================//
//===============================
// 2) SLEEP ON A GIVEN CHANNEL:
//===============================
// Atomically release lock and sleep on chan.
// Reacquires lock when awakened.
// Ref: xv6-x86 OS code
void sleep(struct Channel *chan, struct kspinlock* lk)
{

  //bashof el cpu meshghala anhy process
		struct Env *p = get_cpu_proc();
		struct kspinlock *queueLock= &ProcessQueues.qlock;


	    assert(p!=NULL);
	    assert(lk!=NULL);
	    assert(chan!=NULL);

	    int differentLocks=(lk !=queueLock);

	   if(differentLocks)
	   {
		   acquire_kspinlock(queueLock);
		   release_kspinlock(lk);

	   }

	    p->channel=chan;
	    p->env_status=ENV_BLOCKED;

	    enqueue(&chan->queue,p);

	    sched();

	    p->channel = NULL;



		if(differentLocks)
		{
			release_kspinlock(queueLock);
			acquire_kspinlock(lk);
		}

	}

//==================================================
// 3) WAKEUP ONE BLOCKED PROCESS ON A GIVEN CHANNEL:
//==================================================
// Wake up ONE process sleeping on chan.
// The qlock must be held.
// Ref: xv6-x86 OS code
// chan MUST be of type "struct Env_Queue" to hold the blocked processes
void wakeup_one(struct Channel *chan)
{
    int alreadyHeld =
        holding_kspinlock(&ProcessQueues.qlock);

    if(!alreadyHeld)
    {
        acquire_kspinlock(&ProcessQueues.qlock);
    }

    struct Env* p = dequeue(&(chan->queue));

    if(p != NULL)
    {
        if(isSchedMethodMLFQ())
        {
            p->priority = 0;
            p->Elready_timestamp = read_tsc();
        }

        sched_insert_ready(p);
    }

    if(!alreadyHeld)
    {
        release_kspinlock(&ProcessQueues.qlock);
    }
}
//====================================================
// 4) WAKEUP ALL BLOCKED PROCESSES ON A GIVEN CHANNEL:
//====================================================
// Wake up all processes sleeping on chan.
// The queues lock must be held.
// Ref: xv6-x86 OS code
// chan MUST be of type "struct Env_Queue" to hold the blocked processes
void wakeup_all(struct Channel *chan)
{
    int alreadyHeld =
        holding_kspinlock(&ProcessQueues.qlock);

    if(!alreadyHeld)
    {
        acquire_kspinlock(&ProcessQueues.qlock);
    }

    struct Env* p;

    while((p = dequeue(&(chan->queue))) != NULL)
    {
        if(isSchedMethodMLFQ())
        {
            p->priority = 0;
            p->Elready_timestamp = read_tsc();
        }

        sched_insert_ready(p);
    }

    if(!alreadyHeld)
    {
        release_kspinlock(&ProcessQueues.qlock);
    }
}
