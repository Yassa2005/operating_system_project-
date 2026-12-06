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
/************************************************************************************/

//==================================================================================//
//============================ REQUIRED FUNCTIONS ==================================//
//==================================================================================//

/**************************************************/
/* BLOCK ALLOCATOR */
/**************************************************/


#define BUDDY_PAGE      0xFFFFFFFF
#define MAX_FREE_AREAS  (NUM_OF_UHEAP_PAGES / 2 + 1)
#define PAGE_IDX(va)    (((uint32)(va) - USER_HEAP_START) / PAGE_SIZE)

struct FreeArea
{
	uint32 start;
	uint32 pages;
	LIST_ENTRY(FreeArea) prev_next_info;
};
LIST_HEAD(FreeAreaList, FreeArea);

static struct FreeAreaList freeAreas;
static struct FreeAreaList recycled;
static struct FreeArea nodePool[MAX_FREE_AREAS];
static uint32 nextUnusedNode = 0;
static uint32 uheapPageInfo[NUM_OF_UHEAP_PAGES];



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
		if (va != NULL)
			uheapPageInfo[PAGE_IDX(va)] = BUDDY_PAGE;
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

	uheapPageInfo[PAGE_IDX(va)] = 1;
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


	if (size <= DYN_ALLOC_MAX_BLOCK_SIZE - META_DATA_SIZE)
		return alloc_block(size);


	if (size > USER_HEAP_MAX - USER_HEAP_START)
		return NULL;

	uint32 numPages = ROUNDUP(size, PAGE_SIZE) / PAGE_SIZE;
	uint32 bytes = numPages * PAGE_SIZE;

	struct FreeArea *a, *exact = NULL, *worst = NULL;
	LIST_FOREACH(a, &freeAreas, FreeArea)
	{
		if (a->pages == numPages) { exact = a; break; }
		if (a->pages > numPages && (worst == NULL || a->pages > worst->pages))
			worst = a;
	}

	uint32 va;
	if (exact != NULL)
	{
		va = exact->start;
		LIST_REMOVE(&freeAreas, exact);
		LIST_INSERT_HEAD(&recycled, exact);
	}
	else if (worst != NULL)
	{
		va = worst->start;
		worst->start += bytes;
		worst->pages -= numPages;
	}
	else
	{
		if (uheapPageAllocBreak + bytes > USER_HEAP_MAX)
			return NULL;
		va = uheapPageAllocBreak;
		uheapPageAllocBreak += bytes;
	}

	sys_allocate_user_mem(va, bytes);
	uheapPageInfo[PAGE_IDX(va)] = numPages;
	return (void*) va;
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

	uint32 va = (uint32) virtual_address;

		if (va < uheapPageAllocStart || va >= uheapPageAllocBreak)
			panic("free(): invalid address");

		uint32 info = uheapPageInfo[PAGE_IDX(va)];


		if (va % PAGE_SIZE != 0)
		{
			if (info != BUDDY_PAGE)
				panic("free(): invalid address");
			free_block(virtual_address);
			return;
		}


		if (info == 0 || info == BUDDY_PAGE)
			panic("free(): invalid address");

		uint32 numPages = info;
		uint32 bytes = numPages * PAGE_SIZE;
		uheapPageInfo[PAGE_IDX(va)] = 0;
		sys_free_user_mem(va, bytes);


		struct FreeArea *prev = NULL, *next = NULL;
		LIST_FOREACH(next, &freeAreas, FreeArea)
		{
			if (next->start > va) break;
			prev = next;
		}

		struct FreeArea *merged;
		if (prev != NULL && prev->start + prev->pages * PAGE_SIZE == va)
		{
			prev->pages += numPages;
			merged = prev;
		}
		else
		{
			merged = LIST_FIRST(&recycled);
			if (merged != NULL) LIST_REMOVE(&recycled, merged);
			else                merged = &nodePool[nextUnusedNode++];

			merged->start = va;
			merged->pages = numPages;
			if (prev != NULL) LIST_INSERT_AFTER(&freeAreas, prev, merged);
			else              LIST_INSERT_HEAD(&freeAreas, merged);
		}

		if (next != NULL && merged->start + merged->pages * PAGE_SIZE == next->start)
		{
			merged->pages += next->pages;
			LIST_REMOVE(&freeAreas, next);
			LIST_INSERT_HEAD(&recycled, next);
		}

		if (merged->start + merged->pages * PAGE_SIZE == uheapPageAllocBreak)
		{
			uheapPageAllocBreak = merged->start;
			LIST_REMOVE(&freeAreas, merged);
			LIST_INSERT_HEAD(&recycled, merged);
		}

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
	panic("smalloc() is not implemented yet...!!");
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
	panic("sget() is not implemented yet...!!");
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
