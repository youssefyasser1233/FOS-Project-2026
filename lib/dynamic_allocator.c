/*
 * dynamic_allocator.c
 *
 *  Created on: Sep 21, 2023
 *      Author: HP
 */
#include <inc/assert.h>
#include <inc/string.h>
#include "../inc/dynamic_allocator.h"
#ifdef FOS_KERNEL
#include <kern/mem/kheap.h>
#endif
/************************************************************************************/
//==================================================================================//
//============================== GIVEN FUNCTIONS ===================================//
//==================================================================================//
//TODO: [PROJECT'26.GM#1] DYNAMIC ALLOCATOR - [0] GIVEN FUNCTIONS
//==================================
// [1] INITIALIZE BUDDY FREE LISTS:
//==================================
static int lock_acqu(void)
{
#ifdef FOS_KERNEL
	int held = holding_kspinlock(&klock);
	if(held == 0)
	{
		acquire_kspinlock(&klock);
	}
	return held;
#else
	return 1;
#endif
}
static void lock_release(int held)
{
#ifdef FOS_KERNEL
	if(held==0)
	{
		release_kspinlock(&klock);
	}
#else
	(void)held;
#endif

}
void buddy_init()
{
	//panic("buddy_init is not implemented yet");

	for (int l = BUDDY_LOWER_LEVEL; l <= BUDDY_UPPER_LEVEL; ++l)
	{
		LIST_INIT(&(freeBlockLists[l]));
	}
}
//====================================
// [2] PRINT SIZE OF FREE LISTS:
//====================================
void PrintFreeBlockLists()
{
	for (int i = BUDDY_LOWER_LEVEL; i <= BUDDY_UPPER_LEVEL; ++i)
	{
		cprintf("Level#%d: %d\n", i, LIST_SIZE(&freeBlockLists[i]));
	}
}
/************************************************************************************/

//==================================================================================//
//============================ REQUIRED FUNCTIONS ==================================//
//==================================================================================//
//===========================
// [1] GET BLOCK SIZE:
//===========================
__inline__ uint32 get_block_size(void *va)
{
	struct BlockMetaData*ptr;
	ptr=(struct BlockMetaData *)((uint32)va-META_DATA_SIZE);
	return BLOCK_SIZE(ptr->level);


}
//===========================
// [2] ALLOCATE BLOCK:
//===========================
void*alloc_block(uint32 requiredSize) {
	//lw invalid req
	if (requiredSize== 0|| requiredSize> DYN_ALLOC_MAX_BLOCK_SIZE - META_DATA_SIZE)
		return NULL;

	uint32 totalSize = requiredSize + META_DATA_SIZE;
	int targetlevel = BUDDY_LOWER_LEVEL;
	while (BLOCK_SIZE(targetlevel) < totalSize)
		targetlevel++;

	int held = lock_acqu();

	//first level >= andaha free block

	int level=targetlevel;
	while(level<=BUDDY_UPPER_LEVEL && LIST_EMPTY(&freeBlockLists[level]))
		level++;

	if(level>BUDDY_UPPER_LEVEL)
	{

		void *newPage=create_buddy_space();
		if(newPage==NULL)
		{
			lock_release(held);
			return NULL;
		}


		struct BlockMetaData *firstBlock = (struct BlockMetaData*) newPage;

		firstBlock->level=BUDDY_UPPER_LEVEL;
		firstBlock->is_free=1;

		struct BlockMetaData *secondBlock=(struct BlockMetaData*)
			((uint32)newPage+ BLOCK_SIZE(BUDDY_UPPER_LEVEL));

		secondBlock->level= BUDDY_UPPER_LEVEL;
		secondBlock->is_free=1;


			LIST_INSERT_TAIL(&freeBlockLists[BUDDY_UPPER_LEVEL], firstBlock);
			LIST_INSERT_TAIL(&freeBlockLists[BUDDY_UPPER_LEVEL], secondBlock);

			level=BUDDY_UPPER_LEVEL;

	}

	struct BlockMetaData *blk=LIST_FIRST(&freeBlockLists[level]);
	LIST_REMOVE(&freeBlockLists[level],blk);



//split
	while(level>targetlevel)
	{
	level--;

	struct BlockMetaData *buddy= (struct BlockMetaData*)((uint32)blk + BLOCK_SIZE(level));

	buddy->level=level;
	buddy-> is_free=1;

	LIST_INSERT_HEAD(&freeBlockLists[level],buddy);
	}




	blk->level=targetlevel;
	blk->is_free=0;
	lock_release(held);
	return (void*)((uint32)blk+ META_DATA_SIZE);
}

//===================================================
// [3] FREE BLOCK WITH COALESCING:
//===================================================
void free_block(void *va)
{
			if(va==NULL) {
				return;
			}
			int held = lock_acqu();
			// aashan law msh mawgod bs da asln elmafroud mayhsalsh
			struct BlockMetaData *blck =
					(struct BlockMetaData*)((uint8*)va - META_DATA_SIZE);

			if (blck -> is_free)
			{
				lock_release(held);
				return;
			}


			uint32 lvl = blck -> level;
			uint32 BlckAdd = (uint32)blck;
			uint32 PageStartAdd = BlckAdd & ~ (PAGE_SIZE-1);

			while(lvl<=BUDDY_UPPER_LEVEL)
			{
				uint32 BlckSize = BLOCK_SIZE(lvl);
				uint32 offset = BlckAdd - PageStartAdd;
				uint32 Blckoffset = offset ^ BlckSize;
				uint32 BuddyAdd = PageStartAdd + Blckoffset;

				struct BlockMetaData*buddy=NULL;
				struct BlockMetaData*curr;

				LIST_FOREACH (curr, &freeBlockLists[lvl], BlockMetaData)
				{
					if((uint32)curr==BuddyAdd
							&& curr -> level == lvl &&
							curr -> is_free==1) {
						buddy=curr;
						break;
					}
				}

				if(buddy==NULL)
					break;

				LIST_REMOVE(&freeBlockLists[lvl], buddy);

				if(BuddyAdd<BlckAdd)
					BlckAdd=BuddyAdd;
				lvl++;

				if(lvl>BUDDY_UPPER_LEVEL)
				{
					delete_buddy_space((void*)PageStartAdd);
					lock_release(held);
					return;
				}
					blck=(struct BlockMetaData*)BlckAdd;
					blck -> level=lvl;
					blck->is_free=1;

				}

				blck=(struct BlockMetaData*)BlckAdd;
				blck -> level=lvl;
				blck->is_free=1;

				struct BlockMetaData *currNode;
				LIST_FOREACH(currNode, &freeBlockLists[lvl], BlockMetaData)
				{
					if((uint32) currNode > BlckAdd)
				{
						LIST_INSERT_BEFORE(&freeBlockLists[lvl], currNode , blck);
						lock_release(held);
						return;
					}
				}
				LIST_INSERT_TAIL(&freeBlockLists[lvl], blck);
				lock_release(held);

		}

//=================================================================================//
//============================== BONUS FUNCTION ===================================//
//=================================================================================//

//===========================
// [1] REALLOCATE BLOCK:
//===========================
void *realloc_block(void* va, uint32 newSize)
{
	//TODO: [PROJECT'26.BONUS#1] KERNEL REALLOC - realloc_block
	//Your code is here
	//Comment the following line
	//panic("realloc_block() Not implemented yet");


	//first, if the new size is 0 we free the old block
	int held = lock_acqu();
	if(newSize ==0){
		if (va != NULL)
			free_block(va);

		lock_release(held);
		return NULL;
	}

	//if there is not old block we allocate a new one
	if (va == NULL){
		lock_release(held);
		return alloc_block(newSize);
	}

	//Getting the total size of the old block
	uint32 oldSize = get_block_size(va);

	// Calculate the usable size (excluding metadata)
	uint32 oldUsableSize = oldSize-META_DATA_SIZE;

	// If the new size fits in the old block, we keep the same address
	if(newSize <= oldUsableSize){
		lock_release(held);
		return va;
	}

	// Allocate a new block with the required size
	void *newVa = alloc_block(newSize);

	// If llocation fails we keep the old block as it is
	if (newVa == NULL){
		lock_release(held);
		return NULL;
	}

	//copying the old data into the new block
	memcpy(newVa, va, oldUsableSize);

	//free old block
	free_block(va);
	lock_release(held);
	return newVa;

}
