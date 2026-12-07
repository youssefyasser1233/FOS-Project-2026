#include "kheap.h"

#include <inc/memlayout.h>
#include <inc/dynamic_allocator.h>
#include <kern/conc/sleeplock.h>
#include <kern/proc/user_environment.h>
#include <kern/mem/memory_manager.h>
#include "../conc/kspinlock.h"
#include "../conc/ksemaphore.h"
#include <kern/cpu/cpu.h>

static int32 buddyPages[NUM_OF_KHEAP_PAGES] = {0};
struct infoArr {
	uint32 start_va; //el start address
	int numPages;  // num of free pages gamb baad aamleen block
};
static struct infoArr freeAreas[NUM_OF_KHEAP_PAGES]; //array of free pages aando va number el free w el number of free pages
static int active_free_areas = 0;
static int allocatedPages[NUM_OF_KHEAP_PAGES]={0}; //Meta data beta3t el kernel heap yaany ehh el pages el ana hagezha
static uint32 frameToVa[1024*1024]={0}; //harga3 abos aaleeha alashan el mafrood teb2a l el number of frames msh 3dd el pages
struct kspinlock klock = {.locked = 0,.name = "klock",.cpu = 0}; //declarations betaaet el structs

/************************************************************************************/
//==================================================================================//
//============================== GIVEN FUNCTIONS ===================================//
//==================================================================================//
//TODO: [PROJECT'26.GM#2] KERNEL HEAP - [0] GIVEN FUNCTIONS
//==============================================
// [1] INITIALIZE KERNEL HEAP:
//==============================================
void kheap_init()
{
	//==================================================================================
	//DON'T CHANGE THESE LINES==========================================================
	//==================================================================================
	{
		buddy_init();
		set_kheap_strategy(KHP_PLACE_CUSTOMFIT);
		kheapPageAllocStart = KERNEL_HEAP_START;
		kheapPageAllocBreak = KERNEL_HEAP_START;

	}
	//==================================================================================
	//==================================================================================
}
/************************************************************************************/

//==================================================================================//
//============================ REQUIRED FUNCTIONS ==================================//
//==================================================================================//
/**************************************************/
/* BLOCK ALLOCATOR */
/**************************************************/
void* create_buddy_space()
{
	//TODO: [PROJECT'26.GM#2] KERNEL HEAP - [4] create_buddy_space
	//Your code is here
	//Comment the following line
	//panic("create_buddy_space() not implemented");
	int held = holding_kspinlock(&klock);
	if(held == 0)
	{
		acquire_kspinlock(&klock);
	}


	void* va = kmalloc(PAGE_SIZE);
	if(va == NULL)
	{
		if(held == 0)
		{
			release_kspinlock(&klock);
		}
		return NULL;
	}

	uint32 index = ((uint32)va - KERNEL_HEAP_START) / PAGE_SIZE;
	buddyPages[index] = 1;
	if(held == 0)
	{
		release_kspinlock(&klock);
	}
	return va;
}


void  delete_buddy_space(void *va)
{
	//TODO: [PROJECT'26.GM#2] KERNEL HEAP - [5] delete_buddy_space
	//Your code is here
	//Comment the following line
	//panic("delete_buddy_space() not implemented");
	int held = holding_kspinlock(&klock);
	if(held == 0)
	{
		acquire_kspinlock(&klock);
	}
	if((uint32)va >= kheapPageAllocBreak || (uint32)va < KERNEL_HEAP_START)
	{
		//cprintf("Not valid address"); //momken yeemel moshkela alashan beyhold el lock kol da f beykhod waat
		if(held == 0)
		{
			release_kspinlock(&klock);
		}
		return;
	}
	if((uint32)va%PAGE_SIZE!=0)
	{
		if(held == 0)
		{
			release_kspinlock(&klock);
		}
		return;
	}
	int index = ((uint32)va - KERNEL_HEAP_START) / PAGE_SIZE;
	if(buddyPages[index] == 0)
	{
		if(held == 0)
		{
			release_kspinlock(&klock);
		}
		return;
	}
	buddyPages[index]=0;
	kfree(va);
	if(held == 0)
	{
		release_kspinlock(&klock);
	}
}


/**************************************************/
/* PAGE ALLOCATOR */
/**************************************************/
void* kmalloc(unsigned int size)
{
	//TODO: [PROJECT'26.GM#2] KERNEL HEAP - [6] kmalloc
	//Your code is here
	//Comment the following line
	//kpanic_into_prompt("kmalloc() is not implemented yet...!!");
	/*EFFICIENT IMPLEMENTATION ~O(#FREE BLOCKS + #ALLOCATED PAGES) IS REQUIRED */
	if(size == 0)
		return NULL;
	int held = holding_kspinlock(&klock);
	if(held == 0)
	{
		acquire_kspinlock(&klock);
	}

	if(size <= DYN_ALLOC_MAX_BLOCK_SIZE - META_DATA_SIZE)
	{
		int *ptr = alloc_block(size);// ayezn ngarb
		if(held == 0)
		{
			release_kspinlock(&klock);
		}
		return (void *)ptr;
	}
	uint32 capacity = KERNEL_HEAP_MAX - KERNEL_HEAP_START;
	if(size>capacity)
	{
		if(held==0)
		{
			release_kspinlock(&klock);
		}
		return NULL;

	}

	int pagenum = ROUNDUP(size,PAGE_SIZE)/PAGE_SIZE; //keda ehna ma3ana number of pages w aamlna el checks beta3etna
	int index=-1;
	int maxPage = 0;
	uint32 va; //el virtual address el haythat feh el free
	for(int i = 0; i < active_free_areas; i++)
	{
		if(pagenum == freeAreas[i].numPages)
		{
			index = i; //index el ehna hangeeb meno el virtual address
			va = freeAreas[index].start_va;
			//active_free_areas--; //mehtageen ne2alel el active free area baad el mapping bardo
			//freeAreas[index]=NULL; // ehna lessa mehtageen nesheel el freeAreas[index] neemelaha delete baad ma neemel mapping
			break;
		}
		else if(freeAreas[i].numPages >pagenum && freeAreas[i].numPages > maxPage)
		{
			maxPage = freeAreas[i].numPages;
			index = i;
			va = freeAreas[i].start_va;
		}

	}
	uint32 available_requested_size = pagenum*PAGE_SIZE;
	if(index == -1)
	{
		if(KERNEL_HEAP_MAX - kheapPageAllocBreak < available_requested_size)
		{
		if(held==0)
		{
			release_kspinlock(&klock);
		}
			return NULL;
		}

		else
		{
			va = kheapPageAllocBreak;
		}
	}

	int allocated_frame;
	uint32 current_va = va; //da el virtual address el haytghayar
	for(int i = 0; i < pagenum ;i++)
	{
		struct FrameInfo *infos = NULL;
		allocated_frame = allocate_frame(&infos);
		uint32 add;
		if(allocated_frame != 0)
		{
			for(int j=0; j<i ;j++)
			{
				uint32 *ptr_page_table = NULL;
				uint32 rollback_va = va + (j*PAGE_SIZE);
				struct FrameInfo *old_info = get_frame_info(ptr_page_directory, rollback_va, &ptr_page_table);//alashan nemsah el frame el aamlnalo save f el frameToVa
				uint32 frameNumber = to_frame_number(old_info);
				frameToVa[frameNumber] = 0;
				unmap_frame(ptr_page_directory,rollback_va);
			}
			if(held==0)
			{
				release_kspinlock(&klock);
			}
			return NULL;
		}
		int mapped = map_frame(ptr_page_directory,infos,current_va,PERM_PRESENT|PERM_WRITEABLE);
		if(mapped!=0)
		{
			free_frame(infos);
			for(int j=0 ; j<i ;j++)
			{
				uint32 *ptr_page_table = NULL;
				uint32 rollback_va = va + (j*PAGE_SIZE);
				struct FrameInfo *old_info = get_frame_info(ptr_page_directory, rollback_va, &ptr_page_table);//alashan nemsah el frame el aamlnalo save f el frameToVa
				uint32 frameNumber = to_frame_number(old_info);
				frameToVa[frameNumber] = 0;
				unmap_frame(ptr_page_directory,rollback_va);
			}
			if(held==0)
			{
				release_kspinlock(&klock);
			}
			return NULL;
		}
		add = to_frame_number(infos);
		frameToVa[add]=current_va;
		current_va += PAGE_SIZE;
	}
	if(index==-1)
	{
		kheapPageAllocBreak+=available_requested_size;
	}
	else if(index != -1 && pagenum == freeAreas[index].numPages)
	{
		for(int i=index ; i<active_free_areas-1 ; i++)
		{
			freeAreas[i] = freeAreas[i+1];
		}
		active_free_areas--;
	}
	else if(index != -1 && freeAreas[index].numPages > pagenum)
	{
		freeAreas[index].start_va += available_requested_size;
		freeAreas[index].numPages -= pagenum;
	}
	uint32 pageIndex= (va - KERNEL_HEAP_START)/PAGE_SIZE;
	allocatedPages[pageIndex] = pagenum;
    uint32 currentPageindex = pageIndex+1;
	for(int i=0 ;i<pagenum-1; i++)
	{

		allocatedPages[currentPageindex]=-1;
		currentPageindex++;
	}
	if(held==0)
	{
		release_kspinlock(&klock);
	}


	 return (void *)va;
}

void kfree(void* virtual_address)
{
	//TODO: [PROJECT'26.GM#2] KERNEL HEAP - [7] kfree
	//Your code is here
	//Comment the following line
	//panic("kfree() not implemented");

	/*EFFICIENT IMPLEMENTATION ~O(#FREE BLOCKS + #FREED PAGES) IS REQUIRED */
	int held = holding_kspinlock(&klock);
	if(held == 0)
	{
		acquire_kspinlock(&klock);
	}

	if((uint32)virtual_address < kheapPageAllocStart ||(uint32)virtual_address >= kheapPageAllocBreak) //Checking
	{
		if(held == 0)
		{
			release_kspinlock(&klock);
		}
		panic("Not valid address");
	}
	uint32 pageIndex = ((uint32)virtual_address - KERNEL_HEAP_START) / PAGE_SIZE;
	if(buddyPages[pageIndex] == 1 ) //Law heya taba3 el block
	{
		free_block(virtual_address);
		if(held == 0)
		{
			release_kspinlock(&klock);
		}
		return;
	}
	if((uint32)virtual_address%PAGE_SIZE!=0)
	{
		if(held == 0)
		{
			release_kspinlock(&klock);
		}
		panic("Not valid address");
	}
	if(allocatedPages[pageIndex]<=0)
	{
		if(held == 0)
		{
			release_kspinlock(&klock);
		}
		panic("Not valid address");
	}
	int pagenum = allocatedPages[pageIndex];
	uint32 *ptr_page_table = NULL;
	struct FrameInfo *infos;
	for(int i =0 ; i<pagenum ; i++)
	{
		uint32 new_va = (uint32)virtual_address + i * PAGE_SIZE;//bnlef ala el vas
		infos = get_frame_info(ptr_page_directory,(uint32)new_va,&ptr_page_table); //getting info betaaet el frame mn el va el ana feh delwaaty alashan ageeb el framenum
		uint32 framenum = to_frame_number(infos);
		frameToVa[framenum] = 0;
		allocatedPages[pageIndex+i]= 0;
		unmap_frame(ptr_page_directory,new_va);
	}
	uint32 start_va = (uint32) virtual_address;
	uint32 end_va = (uint32) virtual_address + (pagenum*PAGE_SIZE);
	int leftIndex = -1;
	int rightIndex = -1;
	for(int i=0 ;i<active_free_areas;i++)
	{
		if((freeAreas[i].start_va + (freeAreas[i].numPages*PAGE_SIZE)) == start_va) //left neighbor
		{
			leftIndex = i;
		}
		if(freeAreas[i].start_va == end_va) //right neighbor
		{
			rightIndex = i;
		}
	}
	if(leftIndex == -1 && rightIndex ==-1) //no merge bneemel area zeyada
	{
		freeAreas[active_free_areas].start_va = (uint32) virtual_address;
		freeAreas[active_free_areas].numPages = pagenum;
		active_free_areas ++;
	}
	else if(leftIndex != -1 && rightIndex == -1) //left merge numPages bas btzeed
	{
		freeAreas[leftIndex].numPages+=pagenum;
	}
	else if(leftIndex == -1 && rightIndex != -1) //right merge el start beytghayar w el pages btzeed
	{
		freeAreas[rightIndex].start_va = (uint32) virtual_address;
		freeAreas[rightIndex].numPages+=pagenum;
	}
	else
	{

		freeAreas[leftIndex].numPages= freeAreas[leftIndex].numPages + pagenum +freeAreas[rightIndex].numPages;
		for(int i=rightIndex ;i<active_free_areas-1;i++)
		{
			freeAreas[i] = freeAreas[i+1];
		}
		active_free_areas--;
	}
	if(end_va == kheapPageAllocBreak)
	{
	    for(int i = 0; i < active_free_areas; i++)
	    {
	        uint32 end = freeAreas[i].start_va + (freeAreas[i].numPages * PAGE_SIZE);
	        if(end == kheapPageAllocBreak)
	        {
	            kheapPageAllocBreak = freeAreas[i].start_va;
	            for(int j = i; j < active_free_areas - 1; j++)
	            {
	                freeAreas[j] = freeAreas[j+1];
	            }
	            active_free_areas--;
	            break;
	        }
	    }
	}
	if(held == 0)
	{
		release_kspinlock(&klock);
	}

}

unsigned int kheap_physical_address(unsigned int virtual_address)
{
	//TODO: [PROJECT'26.GM#2] KERNEL HEAP - [8] kheap_physical_address
	//Your code is here
	//Comment the following line
	//panic("kheap_physical_address() is not implemented yet...!!");

	/*EFFICIENT IMPLEMENTATION ~O(1) IS REQUIRED */
	int held = holding_kspinlock(&klock);
	if(held == 0)
	{
		acquire_kspinlock(&klock);
	}

	if(virtual_address< kheapPageAllocStart || virtual_address>=kheapPageAllocBreak)
	{
		if(held == 0)
		{
			release_kspinlock(&klock);
		}
		return 0;
	}

	uint32 *ptr_page_table = NULL;
	struct FrameInfo *infos = get_frame_info(ptr_page_directory,virtual_address,&ptr_page_table);
	if(infos==NULL)
	{
		if(held == 0)
		{
			release_kspinlock(&klock);
		}
		return 0;
	}
	if((ptr_page_table[PTX(virtual_address)] & PERM_PRESENT) == 0)
	{
		if(held == 0)
		{
			release_kspinlock(&klock);
		}
		return 0;
	}
	uint32 pa = to_physical_address(infos);
	uint32 offset = virtual_address%PAGE_SIZE;
	if(held == 0)
	{
		release_kspinlock(&klock);
	}
	return pa+offset;
}

unsigned int kheap_virtual_address(unsigned int physical_address)
{
	//TODO: [PROJECT'26.GM#2] KERNEL HEAP - [9] kheap_virtual_address
	//Your code is here
	//Comment the following line
	//panic("kheap_virtual_address() is not implemented yet...!!");

	/*EFFICIENT IMPLEMENTATION ~O(1) IS REQUIRED */
	int held = holding_kspinlock(&klock);
	if(held == 0)
	{
		acquire_kspinlock(&klock);
	}
	uint32 framenum = physical_address/PAGE_SIZE;
	if(framenum >= number_of_frames)
	{
		if(held == 0)
		{
			release_kspinlock(&klock);
		}
		return 0;

	}

	if(frameToVa[framenum]==0)
	{
		if(held == 0)
		{
			release_kspinlock(&klock);
		}
		return 0;
	}

	uint32 offset = physical_address%PAGE_SIZE;
	uint32 res = frameToVa[framenum] + offset;
	if(held == 0)
	{
		release_kspinlock(&klock);
	}
	return res;
}

//=================================================================================//
//============================== BONUS FUNCTION ===================================//
//=================================================================================//
// krealloc():

//	Attempts to resize the allocated space at "virtual_address" to "new_size" bytes,
//	possibly moving it in the heap.
//	If successful, returns the new virtual_address, in which case the old virtual_address must no longer be accessed.
//	On failure, returns a null pointer, and the old virtual_address remains valid.

//	A call with virtual_address = null is equivalent to kmalloc().
//	A call with new_size = zero is equivalent to kfree().
void *krealloc(void *virtual_address, uint32 new_size)
{
	//TODO: [PROJECT'26.BONUS#1] KERNEL REALLOC - krealloc
	//Your code is here
	//Comment the following line
	panic("krealloc() is not implemented yet...!!");
}
