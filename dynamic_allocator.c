/*
 * dynamic_allocator.c
 *
 *  Created on: Sep 21, 2023
 *      Author: HP
 */
#include <inc/assert.h>
#include <inc/string.h>
#include "../inc/dynamic_allocator.h"

/************************************************************************************/
//==================================================================================//
//============================== GIVEN FUNCTIONS ===================================//
//==================================================================================//
//TODO: [PROJECT'26.GM#1] DYNAMIC ALLOCATOR - [0] GIVEN FUNCTIONS
//==================================
// [1] INITIALIZE BUDDY FREE LISTS:
//==================================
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
	// getting the MetaData of the given virtual address.
	struct BlockMetaData *metadata = ((struct BlockMetaData *) va - 1);
	uint8 lvl = metadata->level;
	uint32 size = 1 << lvl;
	return size;
}
//===========================
// [2] ALLOCATE BLOCK:
//===========================
void *alloc_block(uint32 requiredSize)
{
	if(requiredSize == 0)
		return NULL;
		// adding the meta data size.
		uint32 size = requiredSize + META_DATA_SIZE;
		uint8 lvl = BUDDY_LOWER_LEVEL;
		while (lvl <= BUDDY_UPPER_LEVEL && BLOCK_SIZE(lvl) < size)
		lvl++;

		// if the size greater than 2048 byte.
		if(lvl > BUDDY_UPPER_LEVEL)
		return NULL;

		// saving the target level value to not lose it.
		uint8 level = lvl;
		/*
		 * try to find a empty block in the current level.
		 * if there is no empty blocks search in upper levels.
		 */
		while(level <= BUDDY_UPPER_LEVEL)
		{
			if(!LIST_EMPTY(&freeBlockLists[level]))
			break;
			level++;
		}

		// if there is no empty blocks in the original target level.
		if(level > lvl)
		{
			// if there is no free blocks in the hole list.
			// have to get an empty page and split it throw the levels.
			if(level > BUDDY_UPPER_LEVEL)
			{
				level = BUDDY_UPPER_LEVEL;
				void *page = create_buddy_space();
				// there is no free pages.
				if(page == NULL)
					return NULL;
				// get the first byte of the page to traversing throw it.
				uint8 *first_byte = (uint8 *) page;
				// split the 4KB page into (2KB + 2KB).
				// left block.
				struct BlockMetaData *left_splitted_block = (struct BlockMetaData *)first_byte;
				left_splitted_block->level = level;
				left_splitted_block->is_free = 1;

				// right block.
				struct BlockMetaData *right_splitted_block = (struct BlockMetaData *)
																		(first_byte + BLOCK_SIZE(level));
				right_splitted_block->level = level;
				right_splitted_block->is_free = 1;

				// adding the blocks to the.
				LIST_INSERT_HEAD(&freeBlockLists[level], right_splitted_block);
				LIST_INSERT_HEAD(&freeBlockLists[level], left_splitted_block);
			}

			// splitting.
			// this block will be splitting throw the levels.
			struct BlockMetaData *block_1 = LIST_FIRST(&freeBlockLists[level]);
			// not used any more for this level.
			block_1->is_free = 0;
			LIST_REMOVE(&freeBlockLists[level], block_1);
			while(level > lvl)
			{
				level--;
				// get the half size of the block_1.
				uint32 half_size = BLOCK_SIZE(level);
				struct BlockMetaData *block_2 = (struct BlockMetaData *)((uint8 *) block_1 + half_size);
				block_2->is_free = 1;
				block_2->level = level;
				LIST_INSERT_HEAD(&freeBlockLists[level], block_2);

				// update the meta data of block_1(splitted).
				block_1->level = level;
				block_1->is_free = 0;
			}
			// finally the target block.
			block_1->level = lvl;
			block_1->is_free = 0;
			uint8 *address = (uint8 *)((uint8 *) block_1 + META_DATA_SIZE);
			return (void *)address;
		}
		// found free block in the original target level.
		// from level 4 to level 11.
		else
		{
			struct BlockMetaData *block = LIST_FIRST(&freeBlockLists[level]);
			LIST_REMOVE(&freeBlockLists[level], block);
			// Allocated.
			block->is_free = 0;
			// get the first byte of the block.
			// returning the address starting from the content.
			uint8* address = (uint8 *)((uint8 *)block + META_DATA_SIZE);
			return (void *) address;
		}
		return NULL;
}

//===================================================
// [3] FREE BLOCK WITH COALESCING:
//===================================================
void free_block(void *va)
{
    // Get the metadata of my block
    struct BlockMetaData *metadata = ((struct BlockMetaData *)va - 1);
    uint8 lvl = metadata->level;

    // Keep the start address of my block
    uint32 block_start = (uint32)va;

    while (1 == 1)
    {
        // Mark my block as free
        metadata->is_free = 1;

        // Calculate the size of my block
        uint32 size = 1 << lvl;

        // Calculate Buddy address using XOR
        uint32 buddy_block_start = block_start ^ size;

        // Get Buddy metadata (located before Buddy block)
        struct BlockMetaData *buddy =
            (struct BlockMetaData *)(buddy_block_start - META_DATA_SIZE);

        // If Buddy is not free or has a different level, stop merging
        if (buddy->is_free != 1 || buddy->level != lvl)
        {
            break;
        }

        // Remove Buddy from its FreeBlockLists list
        LIST_REMOVE(&freeBlockLists[lvl], buddy);

        // Select the block with the smallest address
        if (buddy_block_start < block_start)
        {
            block_start = buddy_block_start;
            metadata = buddy;
        }

        // If we reached the upper level, delete the Buddy space
        if (lvl == BUDDY_UPPER_LEVEL)
        {
            delete_buddy_space(metadata);
            return;
        }
        else
        {
            // Move to the next level
            lvl++;
        }
    }

    // Update metadata with the final level
    metadata->level = lvl;

    // Insert the final merged block into its FreeBlockLists list
    LIST_INSERT_HEAD(&freeBlockLists[lvl], metadata);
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
	panic("realloc_block() Not implemented yet");
}
