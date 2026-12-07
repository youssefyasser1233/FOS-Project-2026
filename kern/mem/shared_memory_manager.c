#include <inc/memlayout.h>
#include "shared_memory_manager.h"

#include <inc/mmu.h>
#include <inc/error.h>
#include <inc/string.h>
#include <inc/assert.h>
#include <inc/queue.h>
#include <inc/syscall.h>
#include <inc/environment_definitions.h>
#include <kern/cpu/cpu.h>
#include <kern/proc/user_environment.h>
#include "kheap.h"
#include "memory_manager.h"

void free_share(struct Share* ptrShare);
struct Share* alloc_share(int32 ownerID, char* shareName, uint32 size,
		uint8 isWritable);

/************************************************************************************/
//==================================================================================//
//============================== GIVEN FUNCTIONS ===================================//
//==================================================================================//
//TODO: [PROJECT'26.IM#6] SHARED MEMORY - [0] GIVEN FUNCTIONS
//===========================
// [1] INITIALIZE SHARES:
//===========================
//Initialize the list and the corresponding lock
void sharing_init() {
#if USE_KHEAP
	LIST_INIT(&AllShares.shares_list)
	;
	init_kspinlock(&AllShares.shareslock, "shares lock");
	//init_sleeplock(&AllShares.sharessleeplock, "shares sleep lock");
#else
	panic("not handled when KERN HEAP is disabled");
#endif
}
//===========================
// [2] Allocate ShareHandle:
//===========================
//Allocate ShareHandle object from the local storage of the given env
//Return:
//	a) if found: new ShareHandle object
//	b) else: NULL
struct ShareHandle* allocate_share_handle(struct Env* e) {
	struct ShareHandle* handle = LIST_FIRST(&(e->__fshl__));
	if (handle == NULL)
		return NULL;
	LIST_REMOVE(&(e->__fshl__), handle);
	return handle;
}
//===========================
// [3] Free ShareHandle:
//===========================
//Free ShareHandle object by adding it to the local storage of the given env
void free_share_handle(struct Env* e, struct ShareHandle* shareHandle) {
	if (shareHandle == NULL)
		return;
	memset(shareHandle, 0, sizeof(struct ShareHandle));
	LIST_INSERT_HEAD(&(e->__fshl__), shareHandle);
}
//=========================
// [4] Find Share Object:
//=========================
//Search for the given shared object in the "shareHandles" of the owner env
//Return:
//	a) if found: ID of the shared object
//	b) else: E_SHARED_MEM_NOT_EXISTS
int find_share(int32 ownerID, char* name) {
#if USE_KHEAP
	struct Env* ownerEnv;
	envid2env(ownerID, &ownerEnv, 0);

	int ret = E_SHARED_MEM_NOT_EXISTS;
	struct ShareHandle* shrHandle = NULL;
	acquire_kspinlock(&(ownerEnv->shareHandles.handleslock));
	{
		LIST_FOREACH(shrHandle, &(ownerEnv->shareHandles.share_handles_list),
				ShareHandle)
		{
			//cprintf("shared var name = %s compared with %s\n", name, shr->name);
			if (strcmp(name, shrHandle->name) == 0) {
				//cprintf("%s found\n", name);
				ret = shrHandle->ID;
				break;
			}
		}
	}
	release_kspinlock(&(ownerEnv->shareHandles.handleslock));
	return ret;
#else
	panic("not handled when KERN HEAP is disabled");
#endif
}
/************************************************************************************/

//==================================================================================//
//============================ REQUIRED FUNCTIONS ==================================//
//==================================================================================//
//=====================================
// [1] Alloc & Initialize Share Object:
//=====================================
//Allocates a new shared object and initialize its member
//It dynamically creates the "framesStorage"
//Return: allocatedObject (pointer to struct Share) passed by reference
struct Share* alloc_share(int32 ownerID, char* shareName, uint32 size,
		uint8 isWritable) {
	//TODO: [PROJECT'26.IM#6] SHARED MEMORY - [1] alloc_share
	//Your code is here
	//Comment the following line
	//panic("alloc_share() is not implemented yet...!!");

	if(size==0 || shareName ==NULL|| size >0X7FFFFFFF|| isWritable>1) //handling errors
	{
		return NULL;
	}
	//1. allocate a new shared object
	struct Share* newsh = kmalloc(sizeof(struct Share)); //bn3mel memory lel share obj fel kernel

	if (newsh == NULL) //lw el allocation failed
	return NULL;

	//2.initialize its members
	newsh->ownerID = ownerID;
	newsh->size = size;
	newsh->isWritable = isWritable;
	newsh->references = 1; //lazem yeb2a 1 ashan keda keda el owner haystkhdem el shared obj


	//char by char lel shareName
	uint32 i;
	for (i = 0; i < NAMELEN - 1 && shareName[i] != '\0'; i++) {
		newsh->name[i] = shareName[i];
	}
	newsh->name[i] = '\0';

	//2.2.initialize id w masking out el most significant bit
	// lama va maaya w ayza id
	uint32 va = (uint32) newsh;
	int32 aftermask = va & 0x7FFFFFFF; //0111 1111 1111 1111 1111 1111 1111 1111;
	newsh->ID = aftermask; //aftermask ba hwa el id


	//3.create framesStorage
	//3adad el frames (el pointers bardo)
	uint32 frameNum = newsh->size / PAGE_SIZE;
	if (newsh->size % PAGE_SIZE != 0) {
		frameNum++;
	}



	newsh->framesStorage = kmalloc(frameNum* sizeof(struct FrameInfo*)); //byhgez mesaha fel kernel

	//in case el allocation failed, yeb2a mafesh array f bnfree el new share
	if (newsh->framesStorage == NULL) {
		kfree(newsh);
		return NULL;
	}

	//allocation succeeded
	//4.Initialize it by ZEROs
	uint32 j;
	for (j = 0; j < frameNum; j++) {
		newsh->framesStorage[j] = NULL;
	}

	newsh->handle = NULL;

	return newsh;

}

//=========================
// [2] Create Share Object:
//=========================
int create_shared_object(int32 ownerID, char* shareName, uint32 size,
		uint8 isWritable, void* virtual_address) {
	//TODO: [PROJECT'26.IM#6] SHARED MEMORY - [4] create_shared_object
	//Your code is here
	//Comment the following line
	//panic("create_shared_object() is not implemented yet...!!");

	struct Env* myenv = get_cpu_proc(); //The calling environment
	if(shareName==NULL)
	{
		return E_NO_SHARE;
	}
	char name[NAMELEN];
	int num;
	for(num = 0; num<NAMELEN-1 && shareName[num]!='\0';num++)
	{
		name[num] = shareName[num];
	}
	name[num] ='\0';

	int x = find_share(ownerID, name);
	if (x !=E_SHARED_MEM_NOT_EXISTS) //ashan lw fe shared obj msh mehtagen ne3mel wahed tany
	{
		return E_SHARED_MEM_EXISTS;
	}
	  //1.Allocate and Initialize a new share object + Add it to the “shares_list”

	struct Share* newsh = alloc_share(ownerID, name, size, isWritable); //share obj gded

	if (newsh == NULL) //failed allocation
	{
		return E_NO_SHARE;
	}


	//2.Allocate and Initialize the shareHandle + Add it to the env shareHandles List

	acquire_kspinlock(&myenv->shareHandles.handleslock);
	struct ShareHandle* newHandle = allocate_share_handle(myenv); //new handle lel new share
	release_kspinlock(&myenv->shareHandles.handleslock);
	if (newHandle == NULL)
	//mafesh handles fadya
	//1-yeb2a hanshel el new share w nshelo mn lists
	//2-free it from frames storage
	{

		kfree(newsh->framesStorage); //free the array
		kfree(newsh); //free the share structure(space)
		return E_NO_SHARE_HANDLE;

	}


	//lw elhandles et3mlet mazbot, intialize-ha ba
	//hatkhod nafs baynat el share

	int i;
	for(i=0;i<NAMELEN-1 && name[i]!='\0';i++)
	{
		newHandle->name[i]=name[i];
	}
	newHandle->name[i]='\0';
	newHandle->ID=newsh->ID;


	newsh->handle=newHandle; //nerbthom b baad


	//3.allocate physical frames

	uint32 frameNum = size/PAGE_SIZE;
	if(size%PAGE_SIZE!=0)
	{
		frameNum++;
	}

	for(int i=0;i <frameNum;i++)
	{
		//success
	 int result= allocate_frame(&newsh->framesStorage[i]);


	if(result !=0)// failure of alloc
	{

		//cleanup
		//free prev frames
		for(int j=0;j<i;j++)
		{
			free_frame(newsh->framesStorage[j]);
		}

		//free newhandle
		acquire_kspinlock(&myenv->shareHandles.handleslock);
		free_share_handle(myenv,newHandle);
		release_kspinlock(&myenv->shareHandles.handleslock);

		//free new shared


		//free framestorage
		kfree(newsh->framesStorage);
		kfree(newsh);

		return E_NO_MEM;
	}

	}

	//4.mapping (hanhwel el physical le virtual) + writable permissions
	//5. add to frames_storage
	uint32 va =(uint32)virtual_address;

	 for(int i=0;i<frameNum;i++)
	 {
	int result= map_frame(
			myenv->env_page_directory,
			newsh->framesStorage[i],
			 va+i*PAGE_SIZE,
			 PERM_USER|PERM_WRITEABLE);

	if(result !=0) //failure of mapping
	{
		//cleanup( nafs el fo2 bas hanzwed free frame)

		//free frame (unmap elmapped , free lel not mapped)
		for(int j=0;j<i;j++)
		{
			unmap_frame(myenv->env_page_directory, va+ j*PAGE_SIZE);
		}

			for(int j=i;j<frameNum;j++)
			{
				free_frame(newsh->framesStorage[j]);
			}

				//free newhandle
				acquire_kspinlock(&myenv->shareHandles.handleslock);
				free_share_handle(myenv,newHandle);
				release_kspinlock(&myenv->shareHandles.handleslock);

				//free newsh
				//acquire_kspinlock(&AllShares.shareslock);
				//LIST_REMOVE(&AllShares.shares_list,newsh);

				//release_kspinlock(&AllShares.shareslock);

				//free framestorage
				kfree(newsh->framesStorage);
				kfree(newsh);

				return E_NO_MEM;

	}


 }
	 acquire_kspinlock(&AllShares.shareslock);
	 acquire_kspinlock(&myenv->shareHandles.handleslock);
	 int done = 0;
	 struct ShareHandle* handle = NULL;
	 LIST_FOREACH(handle,&myenv->shareHandles.share_handles_list,ShareHandle)
	 {
		 if(strcmp(handle->name,newHandle->name) == 0)
		 {
			 done=1;
			 break;
		 }
	 }
	if(done == 1)
	{
	    free_share_handle(myenv, newHandle);
	    release_kspinlock(&myenv->shareHandles.handleslock);
	    release_kspinlock(&AllShares.shareslock);
	    for(int j=0;j<frameNum;j++)
	    {
	    	unmap_frame(myenv->env_page_directory,va+j*PAGE_SIZE);
	    }
	    kfree(newsh->framesStorage);
	    kfree(newsh);

	    return E_SHARED_MEM_EXISTS;
	}

	LIST_INSERT_HEAD(&AllShares.shares_list, newsh);
	LIST_INSERT_HEAD(&myenv->shareHandles.share_handles_list, newHandle);

	release_kspinlock(&myenv->shareHandles.handleslock);
	release_kspinlock(&AllShares.shareslock);


	 return newsh->ID;


}

//==============================
// [3] Get Info of Share Object:
//===+===========================
int get_share_info(int32 ownerID, char* shareName, int *size) {
	//TODO: [PROJECT'26.IM#6] SHARED MEMORY - [2] get_share_info
	//Your code is here
	//Comment the following line
	//panic("get_share_info()t is not implemented yet...!!");

	if(size ==NULL)
		return  E_SHARED_MEM_NOT_EXISTS;


	*size=0;

	if(shareName==NULL)
	return E_SHARED_MEM_NOT_EXISTS;

	char name[NAMELEN];
	int num;
	for(num = 0; num < NAMELEN-1 && shareName[num] != '\0'; num++)
	{
	    name[num] = shareName[num];
	}
	name[num] = '\0';

	struct Env *ownerEnv=NULL;

	if(envid2env(ownerID,&ownerEnv,0)<0||ownerEnv==NULL)
		return E_SHARED_MEM_NOT_EXISTS;

	acquire_kspinlock(&AllShares.shareslock);
	acquire_kspinlock(&ownerEnv->shareHandles.handleslock);
	int shareID= E_SHARED_MEM_NOT_EXISTS;

	//awel handle

	struct ShareHandle *handle= LIST_FIRST(&ownerEnv->shareHandles.share_handles_list);

	//awel search name
	while(handle!=NULL)
	{
	 int i=0;

	 while(handle->name[i]!='\0'&&
			 name[i]!='\0'&&
			 handle->name[i]==name[i])
	 {
		 i++;
	 }

	 if(handle->name[i]=='\0'&& name[i]=='\0')
	 {
		 shareID=handle->ID;
		 break;
	 }

	 handle=LIST_NEXT(handle);
	}

	release_kspinlock(&ownerEnv->shareHandles.handleslock);

	if (shareID == E_SHARED_MEM_NOT_EXISTS) {
			release_kspinlock(&AllShares.shareslock);
			return E_SHARED_MEM_NOT_EXISTS;


	}
	else
	{
		uint32 va = (uint32) shareID | 0x80000000; //restore the original va
		struct Share* sharedObj = (struct Share*) va; //bahwel el address to a share pointer
		struct Share* temp=LIST_FIRST(&AllShares.shares_list);
		  while(temp!=NULL&& temp!=sharedObj)
		  {
			  temp=LIST_NEXT(temp);
		  }
		  if(temp==NULL || sharedObj->ID!=shareID)
		  {
			  release_kspinlock(&AllShares.shareslock);
			 return E_SHARED_MEM_NOT_EXISTS;
		  }
		  int localSize = sharedObj->size;
		  release_kspinlock(&AllShares.shareslock);
		  *size = localSize;
		  return shareID;
	}


}

//======================
// [4] Get Share Object:
//======================
int get_shared_object(int shareID, void* virtual_address) {
	//TODO: [PROJECT'26.IM#6] SHARED MEMORY - [6] get_shared_object
	//Your code is here
	//Comment the following line
	//panic("get_shared_object() is not implemented yet...!!");

	struct Env* myenv = get_cpu_proc(); //The calling environment

	if(shareID<0)
	{
		return E_SHARED_MEM_NOT_EXISTS;
	}
	//failure
  uint32 shareVA= (uint32)shareID|0x80000000;
  struct Share* share=(struct Share*)shareVA;

  acquire_kspinlock(&AllShares.shareslock);
  struct Share* temp=LIST_FIRST(&AllShares.shares_list);
  while(temp!=NULL&& temp!=share)
  {
	  temp=LIST_NEXT(temp);
  }
  if(temp==NULL || share->ID!=shareID)
  {
	  release_kspinlock(&AllShares.shareslock);
	 return E_SHARED_MEM_NOT_EXISTS;
  }

  //lw hasal moshkela wehna bn map
  uint32 frameNum= share->size/PAGE_SIZE;
  if(share->size%PAGE_SIZE !=0){
	  frameNum++;
  }


  for(int i=0;i< frameNum;i++)
  {
	  if(share->framesStorage[i]==NULL)
	  {
		  release_kspinlock(&AllShares.shareslock);
		  return E_SHARED_MEM_NOT_EXISTS;
	  }
  }

  uint32 va =(uint32)virtual_address;

  for(int i=0;i<frameNum;i++)
 	 {
 	int result= map_frame(myenv->env_page_directory,
 			share->framesStorage[i],
 			 va+i*PAGE_SIZE,
 			 PERM_USER|(share->isWritable?PERM_WRITEABLE:0));


  if(result !=0)
	  {
	  for(int j=0;j<i;j++)

		  {
		  unmap_frame(myenv->env_page_directory, va+j *PAGE_SIZE);

		  }
	  release_kspinlock(&AllShares.shareslock);
	  return E_NO_MEM;
	  }

}
  //success
    share->references++;
    release_kspinlock(&AllShares.shareslock);
    return 0;
}

//==================================================================================//
//============================== BONUS FUNCTIONS ===================================//
//==================================================================================//
//=========================
// [1] Delete Share Object:
//=========================
//delete the given shared object from the "shares_list"
//it should free its framesStorage and the share object itself
void free_share(struct Share* ptrShare) {
	//TODO: [PROJECT'26.BONUS#4] EXIT #2 - [4] free_share
	//Your code is here
	//Comment the following line
	//panic("free_share() is not implemented yet...!!");

	acquire_kspinlock(&AllShares.shareslock);
	LIST_REMOVE(&AllShares.shares_list,ptrShare);
	release_kspinlock(&AllShares.shareslock);

	kfree(ptrShare->framesStorage);
	kfree(ptrShare);
}

//=========================
// [2] Free Share Object:
//=========================
int delete_shared_object(struct Env* e, int shareID, void *startVA) {
	//TODO: [PROJECT'26.BONUS#4] EXIT #2 - [5] delete_shared_object
	//Your code is here
	//Comment the following line
	//panic("delete_shared_object() is not implemented yet...!!");
uint32 shareVa = (uint32)shareID | 0x80000000; //gebt el va of shared obj mn el id
struct Share* shareptr= (struct Share*)shareVa;

if(shareptr->ID!=shareID)
{
	return E_SHARED_MEM_NOT_EXISTS;
}

int frameNum= shareptr->size / PAGE_SIZE;

if (shareptr->size % PAGE_SIZE != 0) //num of frames
{
	frameNum++;
}

for(int i=0;i<frameNum;i++)//unmapping
{
	unmap_frame(e-> env_page_directory,(uint32)startVA +i*PAGE_SIZE);
}

acquire_kspinlock(&AllShares.shareslock);
shareptr-> references--;
release_kspinlock(&AllShares.shareslock);

if(shareptr-> references==0)
{
		free_share(shareptr);
}
return 0;
}
