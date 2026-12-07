#include <inc/lib.h>

/************************************************************************************/
//==================================================================================//
//============================== GIVEN FUNCTIONS ===================================//
//==================================================================================//
//TODO: [PROJECT'26.IM#2] USER HEAP - [0] GIVEN FUNCTION
int __firstTimeFlag = 1;
void uheap_init()
{
	if(__firstTimeFlag)
	{
		buddy_init();
		uheapPlaceStrategy = sys_get_uheap_strategy();
		uheapPageAllocStart = USER_HEAP_START;
		uheapPageAllocBreak = USER_HEAP_START;
		__firstTimeFlag = 0;
	}
}
static uint32 buddyPages[NUM_OF_UHEAP_PAGES]={0}; //pages that are located as buddy
static uint32 allocatedPages[NUM_OF_UHEAP_PAGES]={0};
struct infoArr {
	uint32 start_va; //el start address
	int numPages;  // num of free pages gamb baad aamleen block
};
static struct infoArr freeAreas[NUM_OF_UHEAP_PAGES]; //array of free pages aando va number el free w el number of free pages
static int active_free_areas = 0;
/************************************************************************************/

//==================================================================================//
//============================ REQUIRED FUNCTIONS ==================================//
//==================================================================================//

/**************************************************/
/* BLOCK ALLOCATOR */
/**************************************************/
//=================================
// [1] CREATE NEW BUDDY SPACE:
//=================================
void* create_buddy_space()
{
	//TODO: [PROJECT'26.IM#2] USER HEAP - [1] create_buddy_space
	//Your code is here
	//Comment the following line
	//panic("create_buddy_space() is not implemented yet...!!");
	void *va = malloc(PAGE_SIZE);
	if(va == NULL)
		return NULL;
	uint32 index = ((uint32)va - uheapPageAllocStart) / PAGE_SIZE;
	buddyPages[index] = 1;
	return va;


}
//=================================
// [2] DELETE EXISTING BUDDY SPACE:
//=================================
void  delete_buddy_space(void *va)
{
	//TODO: [PROJECT'26.IM#2] USER HEAP - [2] delete_buddy_space
	//Your code is here
	//Comment the following line
	//panic("delete_buddy_space() is not implemented yet...!!");
	if((uint32)va >= uheapPageAllocBreak || (uint32)va < uheapPageAllocStart)
	{
		cprintf("Not valid address");
		return;
	}
	if((uint32)va%PAGE_SIZE!=0)
	{
		return;
	}
	int index = ((uint32)va - uheapPageAllocStart) / PAGE_SIZE;
	if(buddyPages[index] == 0)
	{
		return;
	}
	buddyPages[index]=0;
	free(va);
}

/**************************************************/
/* PAGE ALLOCATOR */
/**************************************************/
//=================================
// [3] ALLOCATE SPACE IN USER HEAP:
//=================================

void* malloc(uint32 size)
{
	//==============================================================
	//DON'T CHANGE THIS CODE========================================
	uheap_init();
	if (size == 0) return NULL ;
	//==============================================================
	//TODO: [PROJECT'26.IM#2] USER HEAP - [3] malloc
	//Your code is here
	//Comment the following line
	//panic("malloc() is not implemented yet...!!");
	if(size <= DYN_ALLOC_MAX_BLOCK_SIZE - META_DATA_SIZE)
	{
		return alloc_block(size);
	}
	if(size > USER_HEAP_MAX - USER_HEAP_START)
	{
	    return NULL;
	}
	uint32 rounded_size = ROUNDUP(size,PAGE_SIZE); //elsize el ehna hansta3melo bgd
	int pagenum = rounded_size / PAGE_SIZE;
	int index = -1;
	int maxPages = 0;
	uint32 va; //el virtual address el haythat feh el free
	for(int i=0;i < active_free_areas;i++)
	{
		if(freeAreas[i].numPages == pagenum)
		{
			index = i;
			va = freeAreas[i].start_va;
			break;
		}
		else if(freeAreas[i].numPages > pagenum && freeAreas[i].numPages > maxPages)
		{
			index = i;
			maxPages = freeAreas[i].numPages;
			va = freeAreas[i].start_va;
		}
	}
	if(index==-1) //keda ehna hanzwd el break b el rounded size bas lazem neemel check
	{
		if(rounded_size > USER_HEAP_MAX - uheapPageAllocBreak)
			return NULL;
		else va = uheapPageAllocBreak;
	}
	sys_allocate_user_mem(va,rounded_size);
	if(index == -1)
	{
		uheapPageAllocBreak+=rounded_size;
	}
	else if(index !=-1 && freeAreas[index].numPages == pagenum)
	{
		for(int i = index;i<active_free_areas-1;i++)
		{
			freeAreas[i] = freeAreas[i+1];
		}
		active_free_areas--;
	}
	else if(index != -1 && freeAreas[index].numPages>pagenum)
	{
		freeAreas[index].numPages-=pagenum;
		freeAreas[index].start_va+=rounded_size;
	}
	uint32 pageIndex = (va - uheapPageAllocStart)/PAGE_SIZE;
	allocatedPages[pageIndex] = pagenum;
	return (void *)va;
}

//=================================
// [4] FREE SPACE FROM USER HEAP:
//=================================
void free(void* virtual_address)
{
	//TODO: [PROJECT'26.IM#2] USER HEAP - [5] free
	//Your code is here
	//Comment the following line
	//panic("free() is not implemented yet...!!");
	if((uint32) virtual_address < uheapPageAllocStart || (uint32) virtual_address >=uheapPageAllocBreak)
	{
		panic("Address out of bounds");
	}
	int pageIndex = ((uint32)virtual_address - uheapPageAllocStart)/PAGE_SIZE;
	if(buddyPages[pageIndex]==1)
	{
		free_block(virtual_address);
		return;
	}
	if((uint32)virtual_address %PAGE_SIZE !=0)
	{
		panic("Not valid address");
	}
	if(allocatedPages[pageIndex]==0)
	{
		panic("Not valid address");
	}
	uint32 pagenum = allocatedPages[pageIndex]; //da ehna bngeeb el number of pages betaaet el allocated w negeeb menha el size
	uint32 size = pagenum*PAGE_SIZE;
	sys_free_user_mem((uint32)virtual_address,size);
	uint32 start_va = (uint32) virtual_address;
	uint32 end_va = (uint32)virtual_address +size;
	int leftIndex = -1;
	int rightIndex =-1;
	for(int i=0;i<active_free_areas;i++)
	{
		uint32 start = freeAreas[i].start_va; //starting address
		uint32 end = start + freeAreas[i].numPages * PAGE_SIZE; //ending address
		if(start_va == end) //start_va hwa hwa el hole end
		{
			leftIndex = i;
		}
		if(end_va == start) //end_va hwa hwa el hole start
		{
			rightIndex = i;
		}

	}
	if(leftIndex == -1 && rightIndex ==-1)
	{
		freeAreas[active_free_areas].start_va = start_va;
		freeAreas[active_free_areas].numPages = pagenum;
		active_free_areas++;
	}
	else if(leftIndex != -1 && rightIndex == -1)
	{
		freeAreas[leftIndex].numPages+=pagenum;
	}
	else if(leftIndex == -1 && rightIndex != -1)
	{
		freeAreas[rightIndex].start_va = start_va;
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
	if(end_va == uheapPageAllocBreak)
	{
	    for(int i = 0; i < active_free_areas; i++)
	    {
	        uint32 holeEnd = freeAreas[i].start_va + freeAreas[i].numPages * PAGE_SIZE;
	        if(holeEnd == uheapPageAllocBreak)
	        {
	            uheapPageAllocBreak = freeAreas[i].start_va;
	            for(int j = i; j < active_free_areas - 1; j++)
	            {
	                freeAreas[j] = freeAreas[j+1];
	            }
	            active_free_areas--;
	            break;
	        }
	    }
	}

	allocatedPages[pageIndex] = 0;

}

//=================================
// [5] ALLOCATE SHARED VARIABLE:
//=================================
void* smalloc(char *sharedVarName, uint32 size, uint8 isWritable)
{
	//==============================================================
	//DON'T CHANGE THIS CODE========================================
	uheap_init();
	if (size == 0) return NULL ;
	//==============================================================

	//TODO: [PROJECT'26.IM#6] SHARED MEMORY - [3] smalloc
	//Your code is here
	//Comment the following line
	//panic("smalloc() is not implemented yet...!!");

	if(size> USER_HEAP_MAX- USER_HEAP_START)
		return NULL;

	if(sharedVarName==NULL)
		return NULL;
	uint32 nPages= ROUNDUP(size,PAGE_SIZE)/PAGE_SIZE;
	uint32 totalRequired= nPages*PAGE_SIZE;  //eltotal elhahtago
	int selected=-1; //free area
	uint32 va;
	//search
	for(int i=0;i< active_free_areas; i++)
	{
		//exact
		if(nPages == freeAreas[i].numPages)
		{
			selected=i;
			break;
		}
		else
		{
		//worst
		  if(selected==-1 ||freeAreas[i].numPages>freeAreas[selected].numPages)
		  {
			  if (freeAreas[i].numPages>nPages)
			  selected=i;
		  }

		}

	}
	//mal2nash yeb2a n extend mn el user heap
	if(selected== -1)
	{
		if(totalRequired>USER_HEAP_MAX - uheapPageAllocBreak)
		return NULL;

		va=uheapPageAllocBreak;
	}
	else
	{
		va=freeAreas[selected].start_va;
	}

	if(va<uheapPageAllocStart || va>=USER_HEAP_MAX)
		return NULL;

	//make sure va is on 4kb boundry
	if(va%PAGE_SIZE!=0)
		return NULL;
	if(totalRequired>USER_HEAP_MAX-va)
		return NULL;
	int shareID= sys_create_shared_object(sharedVarName,size,isWritable,(void*)va);
	if(shareID<0)
		return NULL;
	if(selected==-1)
	{
		uheapPageAllocBreak+=totalRequired;
	}
	else
		{

			freeAreas[selected].start_va+=totalRequired;
			freeAreas[selected].numPages-=nPages;
			//lw kolo metakhed
			 if(freeAreas[selected].numPages==0)
			 {
				int jk=selected;
				while(jk<active_free_areas-1)
				{
					freeAreas[jk]=freeAreas[jk+1];
					jk++;
				}
				active_free_areas--;
			 }
		}
 //allocated pages
 uint32 x =(va-USER_HEAP_START)/PAGE_SIZE;
 allocatedPages[x]=nPages;
 return(void*)va;

 }

//========================================
// [6] SHARE ON ALLOCATED SHARED VARIABLE:
//========================================
void* sget(int32 ownerEnvID, char *sharedVarName)
{
	//==============================================================
	//DON'T CHANGE THIS CODE========================================
	uheap_init();
	//==============================================================

	//TODO: [PROJECT'26.IM#6] SHARED MEMORY - [5] sget
	//Your code is here
	//Comment the following line
	//panic("sget() is not implemented yet...!!");

	if(sharedVarName==NULL)
			return NULL;
	int size=0;
	int shareID= sys_get_share_info(ownerEnvID,sharedVarName,&size);
	if(shareID<0||size<=0)
		return NULL;

	if((uint32)size> USER_HEAP_MAX - USER_HEAP_START)
	{
		return NULL;
	}
	uint32 nPages= ROUNDUP(size,PAGE_SIZE)/PAGE_SIZE;
	uint32 totalRequired= nPages*PAGE_SIZE;  //eltotal va elhahtago
	int selected=-1; //free area
	uint32 va;
	//search
	for(int i=0;i< active_free_areas; i++)
	{
			//exact
		if(nPages == freeAreas[i].numPages)
		{
			selected=i;
			break;
		}
		else
		{
			//worst
		if(selected==-1 ||freeAreas[i].numPages>freeAreas[selected].numPages)
		{
			if(freeAreas[i].numPages>nPages)
				selected=i;

		}
		}

	}
		//mal2nash yeb2a n extend mn el user heap
	if(selected== -1)
	{
		if(nPages>(USER_HEAP_MAX - uheapPageAllocBreak)/PAGE_SIZE)
			return NULL;
		va=uheapPageAllocBreak;
	}
	else
	{
		va=freeAreas[selected].start_va;
	}
	if(va<uheapPageAllocStart || va>=USER_HEAP_MAX)
		return NULL;

	//make sure va is on 4kb boundry
	if(va%PAGE_SIZE!=0)
		return NULL;

	if(totalRequired>USER_HEAP_MAX-va)
		return NULL;


	int result =sys_get_shared_object(shareID,(void*)va);
	if(result<0)
	return NULL;
	if(selected==-1)
		{
			uheapPageAllocBreak+=totalRequired;
		}
	else
	{

		freeAreas[selected].start_va+=totalRequired;
		freeAreas[selected].numPages-=nPages;


	    if(freeAreas[selected].numPages==0)
	    {

	    		int j=selected;
	    		while(j<active_free_areas-1)
	    		{
	    			freeAreas[j]=freeAreas[j+1];
	    			j++;
	    		}
	    		active_free_areas--;
	    	 }

}
	uint32 x =(va-USER_HEAP_START)/PAGE_SIZE;
	allocatedPages[x]=nPages;


	 return(void*)va;

}

//==================================================================================//
//============================== BONUS FUNCTIONS ===================================//
//==================================================================================//
//=================================
// FREE SHARED VARIABLE:
//=================================
void sfree(void* virtual_address)
{
	//TODO: [PROJECT'26.BONUS#4] EXIT #2 - [3] Free Shared Variables (sfree)
	//Your code is here
	//Comment the following line
	panic("sfree() is not implemented yet...!!");

}
