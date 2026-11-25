#include "kheap.h"

#include <inc/memlayout.h>
#include <inc/dynamic_allocator.h>
#include <kern/conc/sleeplock.h>
#include <kern/proc/user_environment.h>
#include <kern/mem/memory_manager.h>
#include "../conc/kspinlock.h"
#include "../conc/ksemaphore.h"
#include <kern/cpu/cpu.h>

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

#define MAX_PHYS_FRAMES (1024 * 1024)

 struct KHeapFreeArea
 {
	uint32 sva;
	uint32 size;
	uint8 in_use;
	LIST_ENTRY(KHeapFreeArea) prev_next_info;
};


LIST_HEAD(KHeapFreeList, KHeapFreeArea);

static struct KHeapFreeList kheap_free_list;
static struct KHeapFreeArea free_areas_pool[NUM_OF_KHEAP_PAGES];     //pool to be used in kmalloc and kfree
static uint32 kheap_alloc_sizes[NUM_OF_KHEAP_PAGES]; // size of allocation
static struct kspinlock kheap_lock;
static struct kspinlock buddy_lock;
static uint32 pa_to_kheap_va[MAX_PHYS_FRAMES];
static uint8 is_kheap_meta_init = 0;
static uint8 is_buddy_page[NUM_OF_KHEAP_PAGES];

// lock initialization with key
static inline void init_kheap_structures()
{
	if (!is_kheap_meta_init)
	{
		init_kspinlock(&kheap_lock, "kheap_lock");
		init_kspinlock(&buddy_lock, "buddy_lock");
		LIST_INIT(&kheap_free_list);
		is_kheap_meta_init = 1;
	}
}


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


		void *va = kmalloc(PAGE_SIZE);
		if (va == NULL)
			return NULL;


		acquire_kspinlock(&kheap_lock);
		uint32 page_idx = ((uint32)va - KERNEL_HEAP_START) / PAGE_SIZE;
		is_buddy_page[page_idx] = 1;
		release_kspinlock(&kheap_lock);

		return va;


}

void  delete_buddy_space(void *va)
{
	//TODO: [PROJECT'26.GM#2] KERNEL HEAP - [5] delete_buddy_space
	//Your code is here
	//Comment the following line
	//panic("delete_buddy_space() not implemented");

	if (va == NULL)
			return;

		uint32 page_va = ROUNDDOWN((uint32)va, PAGE_SIZE);
		if (page_va < KERNEL_HEAP_START || page_va >= KERNEL_HEAP_MAX)
		{
			panic("delete_buddy_space: invalid virtual address!");
		}

		acquire_kspinlock(&kheap_lock);
		uint32 page_idx = (page_va - KERNEL_HEAP_START) / PAGE_SIZE;
		if (is_buddy_page[page_idx] == 0)
		{
			release_kspinlock(&kheap_lock);
			panic("delete_buddy_space: page is not a buddy system page!");
		}
		is_buddy_page[page_idx] = 0;
		release_kspinlock(&kheap_lock);

		kfree((void *)page_va);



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

		if (size == 0)
			return NULL;

		init_kheap_structures();

		// block allocator
		if (size <= DYN_ALLOC_MAX_BLOCK_SIZE - META_DATA_SIZE)
		{
			acquire_kspinlock(&buddy_lock);
			void *va = alloc_block(size);
			release_kspinlock(&buddy_lock);
			return va;
		}

		// page allocator

		if (size > KERNEL_HEAP_MAX - KERNEL_HEAP_START)
				return NULL;

		uint32 aligned_size = ROUNDUP(size, PAGE_SIZE);
		uint32 num_pages = aligned_size / PAGE_SIZE;

		// number of pages we want to allocate

		acquire_kspinlock(&kheap_lock);

		struct KHeapFreeArea *exact_fit = NULL;
		struct KHeapFreeArea *worst_fit = NULL;
		struct KHeapFreeArea *curr_area = NULL;

		// custom and worst fit
		if (get_kheap_strategy() == KHP_PLACE_CUSTOMFIT)
		{
			LIST_FOREACH(curr_area, &kheap_free_list, KHeapFreeArea)
			{
				if (curr_area->size == aligned_size)
				{
					exact_fit = curr_area;
					break;
				}
				else if (curr_area->size > aligned_size)
				{
					if (worst_fit == NULL || curr_area->size > worst_fit->size)
					{
						worst_fit = curr_area;
					}
				}
			}
		}
		// save va and size
		uint32 alloc_va = 0;

		if (exact_fit != NULL)
		{

			alloc_va = exact_fit->sva;
			LIST_REMOVE(&kheap_free_list, exact_fit);
			exact_fit->in_use = 0;
		}
		else if (worst_fit != NULL)
		{

			alloc_va = worst_fit->sva;

			uint32 rest_sva = worst_fit->sva + aligned_size;
					uint32 rest_size = worst_fit->size - aligned_size;
					LIST_REMOVE(&kheap_free_list, worst_fit);
					worst_fit->in_use = 0;

					struct KHeapFreeArea *rest = &free_areas_pool[(rest_sva - KERNEL_HEAP_START) / PAGE_SIZE];
					rest->sva = rest_sva;
					rest->size = rest_size;
					rest->in_use = 1;
					LIST_INSERT_HEAD(&kheap_free_list, rest);
		}
		else
		{

			if (KERNEL_HEAP_MAX - kheapPageAllocBreak >= aligned_size)
			{
				alloc_va = kheapPageAllocBreak;
				kheapPageAllocBreak += aligned_size;
			}
			else
			{

				release_kspinlock(&kheap_lock);
				return NULL;
			}
		}



		kheap_alloc_sizes[(alloc_va - KERNEL_HEAP_START) / PAGE_SIZE] = aligned_size;


		for (uint32 i = 0; i < num_pages; i++)
		{
			uint32 current_va = alloc_va + (i * PAGE_SIZE);
			struct FrameInfo *ptr_frame_info = NULL;

			int ret = allocate_frame(&ptr_frame_info);
			if (ret == 0)
			{
				ret = map_frame(ptr_page_directory, ptr_frame_info, current_va, PERM_WRITEABLE);
				if (ret != 0)
					free_frame(ptr_frame_info);
			}

			if (ret != 0)
			{
				release_kspinlock(&kheap_lock);
				kfree((void *)alloc_va);
				return NULL;
			}

			uint32 frame_pa = to_physical_address(ptr_frame_info);
			if (PPN(frame_pa) < MAX_PHYS_FRAMES)
			{
				pa_to_kheap_va[PPN(frame_pa)] = current_va;
			}
		}
		release_kspinlock(&kheap_lock);
		return (void *)alloc_va;

	}




void kfree(void* virtual_address)
{
	//TODO: [PROJECT'26.GM#2] KERNEL HEAP - [7] kfree
	//Your code is here
	//Comment the following line
	//panic("kfree() not implemented");

		init_kheap_structures();

		uint32 va = (uint32)virtual_address;


		if (va < KERNEL_HEAP_START || va >= KERNEL_HEAP_MAX)
		{
			panic("kfree: invalid virtual address outside kernel heap!");
		}


		uint32 page_idx = (va - KERNEL_HEAP_START) / PAGE_SIZE;

		// buddy system block
		if (is_buddy_page[page_idx] == 1)
		{
			acquire_kspinlock(&buddy_lock);
			free_block(virtual_address);
			release_kspinlock(&buddy_lock);
			return;
		}


		// page allocator
		acquire_kspinlock(&kheap_lock);

		uint32 size_to_free = kheap_alloc_sizes[page_idx];
		if (va % PAGE_SIZE != 0 || size_to_free == 0)
		{
			release_kspinlock(&kheap_lock);
			panic("kfree: trying to free an unallocated virtual address!");
		}


		kheap_alloc_sizes[page_idx] = 0;

		uint32 aligned_va = ROUNDDOWN(va, PAGE_SIZE);
		uint32 num_pages = size_to_free / PAGE_SIZE;

		// Unmap frame
		for (uint32 offset = 0; offset < size_to_free; offset += PAGE_SIZE)
		{
			uint32 current_va = va + offset;
			uint32 current_pa = kheap_physical_address(current_va);
			if (current_pa != 0 && PPN(current_pa) < MAX_PHYS_FRAMES)
			{
				pa_to_kheap_va[PPN(current_pa)] = 0;
			}
			unmap_frame(ptr_page_directory, current_va);
		}


		uint32 start = va;
			uint32 size = size_to_free;
			uint32 end = start + size;
			struct KHeapFreeArea *area = NULL;
			struct KHeapFreeArea *prev_area = NULL;


		// assign new free area
			if (end < kheapPageAllocBreak)
			{
				struct KHeapFreeArea *next_area = &free_areas_pool[(end - KERNEL_HEAP_START) / PAGE_SIZE];
				if (next_area->in_use)
				{
					size += next_area->size;
					LIST_REMOVE(&kheap_free_list, next_area);
					next_area->in_use = 0;
				}
			}



			LIST_FOREACH(area, &kheap_free_list, KHeapFreeArea)
				{
					if (area->sva + area->size == start)
					{
						prev_area = area;
						break;
					}
				}
				if (prev_area != NULL)
				{
					start = prev_area->sva;
					size += prev_area->size;
					LIST_REMOVE(&kheap_free_list, prev_area);
					prev_area->in_use = 0;
				}


				if (start + size == kheapPageAllocBreak)
				{
					kheapPageAllocBreak = start;
				}
				else
				{
					area = &free_areas_pool[(start - KERNEL_HEAP_START) / PAGE_SIZE];
					area->sva = start;
					area->size = size;
					area->in_use = 1;
					LIST_INSERT_HEAD(&kheap_free_list, area);
				}

		release_kspinlock(&kheap_lock);


	/*EFFICIENT IMPLEMENTATION ~O(#FREE BLOCKS + #FREED PAGES) IS REQUIRED */

}

unsigned int kheap_physical_address(unsigned int virtual_address)
{
	//TODO: [PROJECT'26.GM#2] KERNEL HEAP - [8] kheap_physical_address
	//Your code is here
	//Comment the following line
	//panic("kheap_physical_address() is not implemented yet...!!");


	uint32 *ptr_page_table = NULL;

		struct FrameInfo *ptr_frame_info = get_frame_info(ptr_page_directory, virtual_address, &ptr_page_table);


		if (ptr_frame_info == NULL || ptr_page_table == NULL)
			return 0;


		if ((ptr_page_table[PTX(virtual_address)] & PERM_PRESENT) == 0)
			return 0;


		uint32 frame_pa = to_physical_address(ptr_frame_info);
		uint32 offset = virtual_address & 0xFFF;

		return frame_pa + offset;



	/*EFFICIENT IMPLEMENTATION ~O(1) IS REQUIRED */
}

unsigned int kheap_virtual_address(unsigned int physical_address)
{
	//TODO: [PROJECT'26.GM#2] KERNEL HEAP - [9] kheap_virtual_address
	//Your code is here
	//Comment the following line
	//panic("kheap_virtual_address() is not implemented yet...!!");

		uint32 frame_idx = PPN(physical_address);
		if (frame_idx >= MAX_PHYS_FRAMES || frame_idx >= number_of_frames)
			return 0;


		uint32 page_va = pa_to_kheap_va[frame_idx];
		if (page_va == 0)
			return 0;

		uint32 offset = physical_address & 0xFFF;
		return page_va + offset;



	/*EFFICIENT IMPLEMENTATION ~O(1) IS REQUIRED */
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
	return NULL;
}
