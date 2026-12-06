#include <inc/lib.h>

/************************************************************************************/
//==================================================================================//
//============================== GIVEN FUNCTIONS ===================================//
//==================================================================================//
//TODO: [PROJECT'26.IM#2] USER HEAP - [0] GIVEN FUNCTION
struct UHeapFreeArea{

	uint32 strat_va;
	uint32 size;
	uint8 in_use;
	LIST_ENTRY(UHeapFreeArea) prev_next_info;
};

LIST_HEAD(UHeapFreeAreaList,UHeapFreeArea);
struct UHeapFreeAreaList free_area_list;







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
//=================================
// [1] CREATE NEW BUDDY SPACE:
//=================================
void* create_buddy_space()
{
	//TODO: [PROJECT'26.IM#2] USER HEAP - [1] create_buddy_space
	//Your code is here
	//Comment the following line
	panic("create_buddy_space() is not implemented yet...!!");
}
//=================================
// [2] DELETE EXISTING BUDDY SPACE:
//=================================
void  delete_buddy_space(void *va)
{
	//TODO: [PROJECT'26.IM#2] USER HEAP - [2] delete_buddy_space
	//Your code is here
	//Comment the following line
	panic("delete_buddy_space() is not implemented yet...!!");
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
	panic("malloc() is not implemented yet...!!");
}

//=================================
// [4] FREE SPACE FROM USER HEAP:
//=================================
void free(void* virtual_address)
{
	//TODO: [PROJECT'26.IM#2] USER HEAP - [5] free
	//Your code is here
	//Comment the following line
	panic("free() is not implemented yet...!!");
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

	struct UHeapFreeArea* exact_fit=NULL;
	struct UHeapFreeArea* worst_fit=NULL;
	struct UHeapFreeArea* current_area;

	uint32 aligned_size=ROUNDUP(size,PAGE_SIZE);

	if(sys_get_uheap_strategy()==UHP_PLACE_CUSTOMFIT){

		LIST_FOREACH(current_area,&free_area_list,UHeapFreeArea){

			if(current_area->size==aligned_size){
				exact_fit=current_area;
				break;
			}

			else if(current_area->size>aligned_size){
				if(worst_fit==NULL||current_area->size>worst_fit->size){
					worst_fit=current_area;
				}

			}
		}
	}

	uint32 alloc_va;
	struct UHeapFreeArea* selected_area=NULL;
	if(exact_fit!=NULL){
		selected_area=exact_fit;
		alloc_va=exact_fit->strat_va;
	}
	else if(worst_fit!=NULL){
		selected_area=worst_fit;
				alloc_va=worst_fit->strat_va;
	}
	else

	{
		if(uheapPageAllocBreak>USER_HEAP_MAX||aligned_size>(USER_HEAP_MAX-uheapPageAllocBreak)){
			return NULL;
		}
				alloc_va=uheapPageAllocBreak;
	}

	int32 result=sys_create_shared_object(sharedVarName, size,  isWritable,(void*)alloc_va);
if(result!=0)
return NULL;

if(selected_area!=NULL){

	if(selected_area->size==aligned_size){
		LIST_REMOVE(&free_area_list,selected_area);
		selected_area->in_use=1;
	}
		 else {
			selected_area->strat_va+=aligned_size;
					selected_area->size-=aligned_size;
		}
}
		else{
			uheapPageAllocBreak+=aligned_size;
		}
	return(void*)alloc_va;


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
	int size=0;
	int share_id=sys_get_share_info(ownerEnvID,sharedVarName,&size);
	if(share_id==E_SHARED_MEM_NOT_EXISTS)
		return NULL;

	struct UHeapFreeArea* exact_fit=NULL;
		struct UHeapFreeArea* worst_fit=NULL;
		struct UHeapFreeArea* current_area;

		uint32 aligned_size=ROUNDUP(size,PAGE_SIZE);

		if(sys_get_uheap_strategy()==UHP_PLACE_CUSTOMFIT){

			LIST_FOREACH(current_area,&free_area_list,UHeapFreeArea){

				if(current_area->size==aligned_size){
					exact_fit=current_area;
					break;
				}

				else if(current_area->size>aligned_size){
					if(worst_fit==NULL||current_area->size>worst_fit->size){
						worst_fit=current_area;
					}

				}
			}
		}

		uint32 alloc_va;
		struct UHeapFreeArea* selected_area=NULL;
		if(exact_fit!=NULL){
			selected_area=exact_fit;
			alloc_va=exact_fit->strat_va;
		}
		else if(worst_fit!=NULL){
			selected_area=worst_fit;
					alloc_va=worst_fit->strat_va;
		}
		else

		{
			if(uheapPageAllocBreak>USER_HEAP_MAX||aligned_size>(USER_HEAP_MAX-uheapPageAllocBreak)){
				return NULL;
			}
					alloc_va=uheapPageAllocBreak;
		}

		int result=sys_get_shared_object(share_id,(void*)alloc_va);

			if(result!=0)
				return NULL;

	if(selected_area!=NULL){

		if(selected_area->size==aligned_size){
			LIST_REMOVE(&free_area_list,selected_area);
			selected_area->in_use=1;
		}
			 else {
				selected_area->strat_va+=aligned_size;
						selected_area->size-=aligned_size;
			}
	}
			else{
				uheapPageAllocBreak+=aligned_size;
			}



	return (void*)alloc_va;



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
