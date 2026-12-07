/*
 * fault_handler.c
 *
 *  Created on: Oct 12, 2022
 *      Author: HP
 */

#include "trap.h"
#include <kern/proc/user_environment.h>
#include <kern/cpu/sched.h>
#include <kern/cpu/cpu.h>
#include <kern/disk/pagefile_manager.h>
#include <kern/mem/memory_manager.h>
#include <kern/mem/kheap.h>

//2014 Test Free(): Set it to bypass the PAGE FAULT on an instruction with this length and continue executing the next one
// 0 means don't bypass the PAGE FAULT
uint8 bypassInstrLength = 0;

//===============================
// REPLACEMENT STRATEGIES
//===============================
//2020
void setPageReplacmentAlgorithmLRU(int LRU_TYPE)
{
	assert(LRU_TYPE == PG_REP_LRU_TIME_APPROX || LRU_TYPE == PG_REP_LRU_LISTS_APPROX);
	_PageRepAlgoType = LRU_TYPE ;
}
void setPageReplacmentAlgorithmCLOCK(){_PageRepAlgoType = PG_REP_CLOCK;}
void setPageReplacmentAlgorithmFIFO(){_PageRepAlgoType = PG_REP_FIFO;}
void setPageReplacmentAlgorithmModifiedCLOCK(){_PageRepAlgoType = PG_REP_MODIFIEDCLOCK;}
/*2018*/ void setPageReplacmentAlgorithmDynamicLocal(){_PageRepAlgoType = PG_REP_DYNAMIC_LOCAL;}
/*2021*/ void setPageReplacmentAlgorithmNchanceCLOCK(int PageWSMaxSweeps){_PageRepAlgoType = PG_REP_NchanceCLOCK;  page_WS_max_sweeps = PageWSMaxSweeps;}
/*2024*/ void setFASTNchanceCLOCK(bool fast){ FASTNchanceCLOCK = fast; };
/*2025*/ void setPageReplacmentAlgorithmOPTIMAL(){ _PageRepAlgoType = PG_REP_OPTIMAL; };

//2020
uint32 isPageReplacmentAlgorithmLRU(int LRU_TYPE){return _PageRepAlgoType == LRU_TYPE ? 1 : 0;}
uint32 isPageReplacmentAlgorithmCLOCK(){if(_PageRepAlgoType == PG_REP_CLOCK) return 1; return 0;}
uint32 isPageReplacmentAlgorithmFIFO(){if(_PageRepAlgoType == PG_REP_FIFO) return 1; return 0;}
uint32 isPageReplacmentAlgorithmModifiedCLOCK(){if(_PageRepAlgoType == PG_REP_MODIFIEDCLOCK) return 1; return 0;}
/*2018*/ uint32 isPageReplacmentAlgorithmDynamicLocal(){if(_PageRepAlgoType == PG_REP_DYNAMIC_LOCAL) return 1; return 0;}
/*2021*/ uint32 isPageReplacmentAlgorithmNchanceCLOCK(){if(_PageRepAlgoType == PG_REP_NchanceCLOCK) return 1; return 0;}
/*2021*/ uint32 isPageReplacmentAlgorithmOPTIMAL(){if(_PageRepAlgoType == PG_REP_OPTIMAL) return 1; return 0;}

//===============================
// PAGE BUFFERING
//===============================
void enableModifiedBuffer(uint32 enableIt){_EnableModifiedBuffer = enableIt;}
uint8 isModifiedBufferEnabled(){  return _EnableModifiedBuffer ; }

void enableBuffering(uint32 enableIt){_EnableBuffering = enableIt;}
uint8 isBufferingEnabled(){  return _EnableBuffering ; }

void setModifiedBufferLength(uint32 length) { _ModifiedBufferLength = length;}
uint32 getModifiedBufferLength() { return _ModifiedBufferLength;}

//===============================
// FAULT HANDLERS
//===============================

//==================
// [0] INIT HANDLER:
//==================
void fault_handler_init()
{
	//setPageReplacmentAlgorithmLRU(PG_REP_LRU_LISTS_APPROX);
	setPageReplacmentAlgorithmFIFO();
}
//==================
// [1] MAIN HANDLER:
//==================
/*2022*/
uint32 last_eip = 0;
uint32 before_last_eip = 0;
uint32 last_fault_va = 0;
uint32 before_last_fault_va = 0;
int8 num_repeated_fault  = 0;
extern uint32 sys_calculate_free_frames() ;

struct Env* last_faulted_env = NULL;
void fault_handler(struct Trapframe *tf)
{
	/******************************************************/
	// Read processor's CR2 register to find the faulting address
	uint32 fault_va = rcr2();
	//cprintf("************Faulted VA = %x************\n", fault_va);
	//	print_trapframe(tf);
	/******************************************************/

	//If same fault va for 3 times, then panic
	//UPDATE: 3 FAULTS MUST come from the same environment (or the kernel)
	struct Env* cur_env = get_cpu_proc();

	if (last_fault_va == fault_va && last_faulted_env == cur_env)
	{
		num_repeated_fault++ ;
		if (num_repeated_fault == 3)
		{
			print_trapframe(tf);
			panic("Failed to handle fault! fault @ at va = %x from eip = %x causes va (%x) to be faulted for 3 successive times\n", before_last_fault_va, before_last_eip, fault_va);
		}
	}
	else
	{
		before_last_fault_va = last_fault_va;
		before_last_eip = last_eip;
		num_repeated_fault = 0;
	}
	last_eip = (uint32)tf->tf_eip;
	last_fault_va = fault_va ;
	last_faulted_env = cur_env;
	/******************************************************/

	//2017: Check stack overflow for Kernel
	int userTrap = 0;
	if ((tf->tf_cs & 3) == 3) {
		userTrap = 1;
	}

	if (!userTrap)
	{
		struct CpuInfo* c = mycpu();
		//cprintf("trap from KERNEL\n");
		if (cur_env && fault_va >= (uint32)cur_env->kstack && fault_va < (uint32)cur_env->kstack + PAGE_SIZE)
			panic("User Kernel Stack: overflow exception!");
		else if (fault_va >= (uint32)c->stack && fault_va < (uint32)c->stack + PAGE_SIZE)
			panic("Sched Kernel Stack of CPU #%d: overflow exception!", c - cpus);
#if USE_KHEAP
		if (fault_va >= KERNEL_HEAP_MAX)
			panic("Kernel: heap overflow exception!");
#endif
	}
	//2017: Check stack underflow for User
	else
	{
		//cprintf("trap from USER\n");
		if (fault_va >= USTACKTOP && fault_va < USER_TOP)
			panic("User: stack underflow exception!");
	}

	//get a pointer to the environment that caused the fault at runtime
	struct Env* faulted_env = cur_env;
	if (faulted_env == NULL)
	{
		cprintf("\nFaulted VA = %x\n", fault_va);
		print_trapframe(tf);
		panic("faulted env == NULL!");
	}
	//check the faulted address, is it a table or not ?
	//If the directory entry of the faulted address is NOT PRESENT then
	if (userTrap && fault_va >= USER_LIMIT)//3ashan el User may2darsh ye3mel Access lel Kernel Address.
	{
	    env_exit();
	    return;
	}
	if ( (faulted_env->env_page_directory[PDX(fault_va)] & PERM_PRESENT) != PERM_PRESENT)
	{
		// we have a table fault =============================================================
		//		cprintf("[%s] user TABLE fault va %08x\n", curenv->prog_name, fault_va);
		//		print_trapframe(tf);

		faulted_env->tableFaultsCounter ++ ;

		//cprintf("table fault @va = %x, from env %s - %d\n", fault_va, faulted_env->prog_name, faulted_env->env_id);
		//print_trapframe(tf);

		table_fault_handler(faulted_env, fault_va);
	}
	else
	{
		if (userTrap)
		{
			/*============================================================================================*/
			//TODO: [PROJECT'26.GM#3] FAULT HANDLER I - [11] Check for invalid pointers
			//(e.g. pointing to unmarked user heap page, kernel or wrong access rights),
			//your code is here
			int perms = pt_get_page_permissions(faulted_env->env_page_directory, fault_va);

			if (fault_va >= USER_HEAP_START && fault_va < USER_HEAP_MAX && (perms & PERM_UHPAGE) == 0)
			{
			    env_exit();
			    return;
			}
			if ((perms & PERM_PRESENT) != 0)
			{
			    env_exit();
			    return;
			}

			/*============================================================================================*/
		}

		/*2022: Check if fault due to Access Rights */
		int perms = pt_get_page_permissions(faulted_env->env_page_directory, fault_va);
		if (perms & PERM_PRESENT)
			panic("Page @va=%x is exist! page fault due to violation of ACCESS RIGHTS\n", fault_va) ;
		/*============================================================================================*/

		// we have normal page fault =============================================================
		faulted_env->pageFaultsCounter ++ ;

//		cprintf("[%08s] user PAGE fault va %08x\n", faulted_env->prog_name, fault_va);
//		cprintf("\nPage working set BEFORE fault handler...\n");
//		env_page_ws_print(faulted_env);
		//int ffb = sys_calculate_free_frames();

		if(isBufferingEnabled())
		{
			__page_fault_handler_with_buffering(faulted_env, fault_va);
		}
		else
		{
			page_fault_handler(faulted_env, fault_va);
		}

		//2026: IF SUCCESSFULLY HANDLE THE FAULT, RESET THE REPETITION VALUE (Bug is handled el7 :))
		//To avoid considering 3 successive SUCCESSFUL faults on same page as an error
		{
			num_repeated_fault = 0;
			last_eip = 0;
			before_last_eip = 0;
			last_fault_va = 0;
			before_last_fault_va = 0;
		}
//		cprintf("\nPage working set AFTER fault handler...\n");
//		env_page_ws_print(faulted_env);
		//		int ffa = sys_calculate_free_frames();
		//		cprintf("fault handling @%x: difference in free frames (after - before = %d)\n", fault_va, ffa - ffb);
	}

	/*************************************************************/
	//Refresh the TLB cache
	tlbflush();
	/*************************************************************/
}


//=========================
// [2] TABLE FAULT HANDLER:
//=========================
void table_fault_handler(struct Env * curenv, uint32 fault_va)
{
	//cprintf("table_fault_handler @%x\n", fault_va);
	//panic("table_fault_handler() is not implemented yet...!!");
	//Check if it's a stack page
	uint32* ptr_table;
#if USE_KHEAP
	{
		ptr_table = create_page_table(curenv->env_page_directory, (uint32)fault_va);
	}
#else
	{
		__static_cpt(curenv->env_page_directory, (uint32)fault_va, &ptr_table);
	}
#endif
}

//=========================
// [3] PAGE FAULT HANDLER:
//=========================
/* Calculate the number of page faults according th the OPTIMAL replacement strategy
 * Given:
 * 	1. Initial Working Set List (that the process started with)
 * 	2. Max Working Set Size
 * 	3. Page References List (contains the stream of referenced VAs till the process finished)
 *
 * 	IMPORTANT: This function SHOULD NOT change any of the given lists
 */
int get_optimal_num_faults(struct WS_List *initWorkingSet, int maxWSSize, struct PageRef_List *pageReferences)
{
	panic("get_optimal_num_faults() is not implemented yet...!!");
}

void page_fault_handler(struct Env * faulted_env, uint32 fault_va)
{
#if USE_KHEAP
	struct WorkingSetElement *victimWSElement = NULL;
	uint32 activeWSSize = LIST_SIZE(&(faulted_env->page_WS_active_list));
	uint32 secondWSSize = LIST_SIZE(&(faulted_env->page_WS_second_list));
#else
	int iWS =faulted_env->page_last_WS_index;
	uint32 activeWSSize = env_page_ws_get_size(faulted_env);
#endif
	if(activeWSSize + secondWSSize < (faulted_env->page_WS_max_size))
	{
		if(isPageReplacmentAlgorithmFIFO())
		{
			//TODO: [PROJECT'26.GM#3] FAULT HANDLER I - [12] Placement
			//Your code is here
			uint32 aligned_va = ROUNDDOWN(fault_va, PAGE_SIZE);
			struct FrameInfo* ptr_frame_info = NULL;
			allocate_frame(&ptr_frame_info);
			map_frame(faulted_env->env_page_directory, ptr_frame_info, aligned_va, PERM_USER | PERM_WRITEABLE | PERM_PRESENT);
			int ret = pf_read_env_page(faulted_env , (void*)aligned_va);
			if(ret == E_PAGE_NOT_EXIST_IN_PF)
			{
				if( (aligned_va >= USTACKBOTTOM && aligned_va < USTACKTOP) || (aligned_va >= USER_HEAP_START && aligned_va < USER_HEAP_MAX) )
				{
					memset((void*)aligned_va, 0, PAGE_SIZE);
				}
				else
				{
					unmap_frame(faulted_env->env_page_directory, aligned_va);
					env_exit();
					return;
				}
			}
			else if (ret != 0)
			{
			    panic("Failed to read page from page file");
			}
			struct WorkingSetElement* new_elem = env_page_ws_list_create_element(faulted_env, aligned_va);

			if (faulted_env->page_last_WS_element == NULL)
			{
			    LIST_INSERT_TAIL(&(faulted_env->page_WS_active_list), new_elem);
			}
			else
			{
			    LIST_INSERT_BEFORE(&(faulted_env->page_WS_active_list), faulted_env->page_last_WS_element,new_elem);
			}

			if (aligned_va >= USER_HEAP_START && aligned_va < USER_HEAP_MAX)
			{
			    ptr_frame_info->wse = new_elem;
			}

			if (LIST_SIZE(&(faulted_env->page_WS_active_list)) == faulted_env->page_WS_max_size && faulted_env->page_last_WS_element == NULL)
			{
			    faulted_env->page_last_WS_element = LIST_FIRST(&(faulted_env->page_WS_active_list));
			}
			//Comment the following line
			//panic("page_fault_handler().FIFO PLACEMENT is not implemented yet...!!");
		}
		else if(isPageReplacmentAlgorithmLRU(PG_REP_LRU_LISTS_APPROX))
		{
			//TODO: [PROJECT'26.IM#1] FAULT HANDLER II - [2] LRU Placement
			//Your code is here
			//Comment the following line
			//panic("page_fault_handler().LRU PLACEMENT is not implemented yet...!!");
			uint32 aligned_va = ROUNDDOWN(fault_va, PAGE_SIZE);
			//struct WorkingSetElement* victim =faulted_env->page_last_WS_element; //hanst3melhom f el fifo bas
			//uint32 victim_va = victim->virtual_address;
			struct WorkingSetElement* found = NULL;
			struct WorkingSetElement* it = NULL;
			uint32 max = faulted_env->page_WS_max_size - faulted_env->page_2nd_WS_size;
			LIST_FOREACH(it,&(faulted_env->page_WS_second_list),WorkingSetElement)
			{
				if(it->virtual_address == aligned_va)
				{
					found=it;
					break;
				}
			}
			if(found != NULL)
			{
				LIST_REMOVE(&faulted_env->page_WS_second_list,found);
				if(activeWSSize >= max)
				{
					struct WorkingSetElement *last = LIST_LAST(&(faulted_env->page_WS_active_list));
					LIST_REMOVE(&(faulted_env->page_WS_active_list),last);
					LIST_INSERT_HEAD(&(faulted_env->page_WS_second_list), last);
					pt_set_page_permissions(faulted_env->env_page_directory,last->virtual_address,0, PERM_PRESENT);
				}
				LIST_INSERT_HEAD(&(faulted_env->page_WS_active_list), found);
				pt_set_page_permissions(faulted_env->env_page_directory,found->virtual_address,PERM_PRESENT, 0);
				return;
			}
			struct FrameInfo *infos = NULL;
			allocate_frame(&infos);
			map_frame(faulted_env->env_page_directory,infos,aligned_va,PERM_USER| PERM_WRITEABLE);
			int ret = pf_read_env_page(faulted_env, (void*) aligned_va);
			if(ret == E_PAGE_NOT_EXIST_IN_PF){
				if((aligned_va >= USTACKBOTTOM && aligned_va < USTACKTOP) || (aligned_va >= USER_HEAP_START && aligned_va < USER_HEAP_MAX))
				{
					memset((void*)aligned_va, 0, PAGE_SIZE);
				}
				else
				{
					unmap_frame(faulted_env->env_page_directory, aligned_va);
					env_exit();
					return;
				}
			}
			else if(ret != 0)
			{
				panic("Failed to read page from page file");
			}
			if(activeWSSize >= max)
			{
				struct WorkingSetElement *last = LIST_LAST(&(faulted_env->page_WS_active_list));
				LIST_REMOVE(&(faulted_env->page_WS_active_list) , last);
				LIST_INSERT_HEAD(&(faulted_env->page_WS_second_list), last);
				pt_set_page_permissions(faulted_env->env_page_directory , last->virtual_address ,0 , PERM_PRESENT);
			}
		struct WorkingSetElement* new_elem = env_page_ws_list_create_element(faulted_env,aligned_va);
		LIST_INSERT_HEAD(&(faulted_env->page_WS_active_list), new_elem);
		if((aligned_va < USER_HEAP_MAX && aligned_va >= USER_HEAP_START)){
			infos->wse = new_elem;
		}
	   }
	}
	else
	{
		if (isPageReplacmentAlgorithmFIFO())
		{
			//TODO: [PROJECT'26.IM#1] FAULT HANDLER II - [1] FIFO Replacement
			//Your code is here
			uint32 aligned_va = ROUNDDOWN(fault_va, PAGE_SIZE);
			struct WorkingSetElement* victim =faulted_env->page_last_WS_element;
			uint32 victim_va = victim->virtual_address;
			uint32 perms = pt_get_page_permissions(faulted_env->env_page_directory, victim_va);
			uint32 *ptr_page_table = NULL;
			struct FrameInfo* ptr_frame_info = get_frame_info(faulted_env->env_page_directory ,victim_va,&ptr_page_table);
			if ((perms & PERM_MODIFIED)!=0){
				pf_update_env_page(faulted_env, victim_va,ptr_frame_info);
			}
			struct WorkingSetElement* next_victim = LIST_NEXT(victim);
			if (next_victim == NULL)
			{
			    next_victim =LIST_FIRST(&(faulted_env->page_WS_active_list));
			}

			ptr_frame_info->wse = NULL;
			unmap_frame(faulted_env->env_page_directory, victim_va);

			struct FrameInfo* new_frame = NULL;
			allocate_frame(&new_frame);
			map_frame(faulted_env->env_page_directory, new_frame, aligned_va, PERM_USER| PERM_WRITEABLE);
			int ret = pf_read_env_page(faulted_env, (void*)aligned_va);
			if(ret == E_PAGE_NOT_EXIST_IN_PF)
			{
				if((aligned_va >= USTACKBOTTOM && aligned_va < USTACKTOP) || (aligned_va >=USER_HEAP_START && aligned_va < USER_HEAP_MAX))
				{
					memset((void*)aligned_va,0,PAGE_SIZE);
				}
				else
				{
					unmap_frame(faulted_env->env_page_directory,aligned_va);
					LIST_REMOVE(&(faulted_env->page_WS_active_list),victim);
					if( next_victim == victim ){
					faulted_env->page_last_WS_element = NULL;
					}
					else
					{
					faulted_env->page_last_WS_element = next_victim;
					}
					kfree(victim);
					env_exit();
					return;

				}

			}
			else if (ret != 0)
			{
			    panic("Failed to read page from page file");
			}

			victim->virtual_address = aligned_va;
			victim->time_stamp = 0;
			victim->sweeps_counter = 0;
			if(aligned_va < USER_HEAP_MAX && aligned_va >= USER_HEAP_START)
			{
				new_frame->wse = victim;
			}
			faulted_env->page_last_WS_element = next_victim;


			//Comment the following line
			//panic("page_fault_handler().FIFO REPLACEMENT is not implemented yet...!!");
		}
		else if (isPageReplacmentAlgorithmLRU(PG_REP_LRU_LISTS_APPROX))
		{
			//TODO: [PROJECT'26.IM#1] FAULT HANDLER II - [3] LRU Replacement
			//Your code is here
			//Comment the following line
			//panic("page_fault_handler().LRU REPLACEMENT is not implemented yet...!!");
			uint32 aligned_va = ROUNDDOWN(fault_va, PAGE_SIZE);
			struct WorkingSetElement* found = NULL;
			struct WorkingSetElement* it = NULL;
			uint32 max = faulted_env->page_WS_max_size - faulted_env->page_2nd_WS_size;
			LIST_FOREACH(it, &(faulted_env->page_WS_second_list),WorkingSetElement)
			{
				if (it->virtual_address == aligned_va)
				{
					found = it;
					break;
				}
			}
			if (found != NULL)
			{
				LIST_REMOVE(&faulted_env->page_WS_second_list, found);
				if (activeWSSize >= max) {
					struct WorkingSetElement *last = LIST_LAST(&(faulted_env->page_WS_active_list));
					LIST_REMOVE(&(faulted_env->page_WS_active_list), last);
					LIST_INSERT_HEAD(&(faulted_env->page_WS_second_list), last);
					pt_set_page_permissions(faulted_env->env_page_directory,last->virtual_address, 0, PERM_PRESENT);
				}
				LIST_INSERT_HEAD(&(faulted_env->page_WS_active_list), found);
				pt_set_page_permissions(faulted_env->env_page_directory,found->virtual_address, PERM_PRESENT, 0);
				return;
			}
			struct WorkingSetElement* victim = LIST_LAST(&(faulted_env->page_WS_second_list));
			uint32 vic_va = victim->virtual_address;
			int per = pt_get_page_permissions(faulted_env->env_page_directory,vic_va);
			uint32 *ptr_page_table=NULL;
			struct FrameInfo *infos = get_frame_info(faulted_env->env_page_directory,vic_va,&ptr_page_table);
			if((per & PERM_MODIFIED) != 0)
			{
				pf_update_env_page(faulted_env,vic_va,infos);
			}
			infos->wse =NULL;
			unmap_frame(faulted_env->env_page_directory,vic_va);
			LIST_REMOVE(&(faulted_env->page_WS_second_list),victim);
			kfree(victim);
			struct FrameInfo *newInfos = NULL;
			allocate_frame(&newInfos);
			map_frame(faulted_env->env_page_directory,newInfos,aligned_va,PERM_USER| PERM_WRITEABLE);
			int rets = pf_read_env_page(faulted_env,(void*)aligned_va);
			if (rets == E_PAGE_NOT_EXIST_IN_PF)
			{
				if ((aligned_va >= USTACKBOTTOM && aligned_va < USTACKTOP)|| (aligned_va >= USER_HEAP_START && aligned_va < USER_HEAP_MAX))
				{
					memset((void*) aligned_va, 0, PAGE_SIZE);
				}
				else
				{
					unmap_frame(faulted_env->env_page_directory,aligned_va);
					env_exit();
					return;
				}
			}
			else if (rets != 0)
			{
			    panic("Failed to read page from page file");
			}
			if(activeWSSize >= max)
			{
				struct WorkingSetElement *last = LIST_LAST(&(faulted_env->page_WS_active_list));
				LIST_REMOVE(&(faulted_env->page_WS_active_list), last);
				LIST_INSERT_HEAD(&(faulted_env->page_WS_second_list), last);
				pt_set_page_permissions(faulted_env->env_page_directory,last->virtual_address,0, PERM_PRESENT);
			}
			struct WorkingSetElement* envs = env_page_ws_list_create_element(faulted_env,aligned_va);
			LIST_INSERT_HEAD(&(faulted_env->page_WS_active_list), envs);
			if (aligned_va >= USER_HEAP_START && aligned_va < USER_HEAP_MAX)
			{
			    newInfos->wse = envs;
			}


			}


	}

}

void __page_fault_handler_with_buffering(struct Env * curenv, uint32 fault_va)
{
	panic("this function is not required...!!");
}
