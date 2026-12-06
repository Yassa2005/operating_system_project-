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
struct Share* alloc_share(int32 ownerID, char* shareName, uint32 size, uint8 isWritable);

/************************************************************************************/
//==================================================================================//
//============================== GIVEN FUNCTIONS ===================================//
//==================================================================================//
//TODO: [PROJECT'26.IM#6] SHARED MEMORY - [0] GIVEN FUNCTIONS
//===========================
// [1] INITIALIZE SHARES:
//===========================
//Initialize the list and the corresponding lock
void sharing_init()
{
#if USE_KHEAP
	LIST_INIT(&AllShares.shares_list) ;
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
struct ShareHandle* allocate_share_handle(struct Env* e)
{
	struct ShareHandle* handle = LIST_FIRST(&(e->__fshl__));
	if (handle == NULL) return NULL;
	LIST_REMOVE(&(e->__fshl__), handle);
	return handle;
}
//===========================
// [3] Free ShareHandle:
//===========================
//Free ShareHandle object by adding it to the local storage of the given env
void free_share_handle(struct Env* e, struct ShareHandle* shareHandle)
{
	if (shareHandle == NULL) return ;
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
int find_share(int32 ownerID, char* name)
{
#if USE_KHEAP
	struct Env* ownerEnv;

	if(envid2env(ownerID, &ownerEnv, 0) != 0)
		return E_SHARED_MEM_NOT_EXISTS;


	int ret = E_SHARED_MEM_NOT_EXISTS;
	struct ShareHandle* shrHandle = NULL;
	acquire_kspinlock(&(ownerEnv->shareHandles.handleslock));
	{
		LIST_FOREACH(shrHandle, &(ownerEnv->shareHandles.share_handles_list), ShareHandle)
		{
			//cprintf("shared var name = %s compared with %s\n", name, shr->name);
			if(strcmp(name, shrHandle->name)==0)
			{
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
struct Share* alloc_share(int32 ownerID, char* shareName, uint32 size, uint8 isWritable)
{
	//TODO: [PROJECT'26.IM#6] SHARED MEMORY - [1] alloc_share
	//Your code is here
	//Comment the following line

	struct Share* shared_obj= kmalloc(sizeof(struct Share ));

	if(shared_obj==NULL)
	{
		return NULL;
	}

	shared_obj->ownerID= ownerID;

	int i;

for(i=0; i<NAMELEN-1 && shareName[i] != '\0'; i++){

	shared_obj->name[i]=shareName[i];
}
shared_obj->name[i]='\0';

shared_obj->size=size;
shared_obj->isWritable=isWritable;
shared_obj->references=1;
shared_obj->ID=(uint32)shared_obj&0x7FFFFFFF;

uint32 num_of_pages=ROUNDUP(size , PAGE_SIZE)/PAGE_SIZE;
shared_obj->framesStorage=kmalloc(num_of_pages*sizeof(struct FrameInfo* ));

if(shared_obj->framesStorage==NULL){
	kfree(shared_obj);
	return NULL;
}

for(int y=0;y<num_of_pages;y++){
	shared_obj->framesStorage[y]=NULL;
}


return shared_obj;




}


//=========================
// [2] Create Share Object:
//=========================
int create_shared_object(int32 ownerID, char* shareName, uint32 size, uint8 isWritable, void* virtual_address)
{
	//TODO: [PROJECT'26.IM#6] SHARED MEMORY - [4] create_shared_object
	//Your code is here
	//Comment the following line


	struct Env* myenv = get_cpu_proc(); //The calling environment

	int found_obj=find_share(ownerID,shareName);
	if(found_obj!=E_SHARED_MEM_NOT_EXISTS)
	return E_SHARED_MEM_EXISTS;

	struct Share* share_obj=alloc_share(ownerID,  shareName,  size,  isWritable);
	if(share_obj==NULL)
		return E_NO_SHARE;


	struct ShareHandle* handle=allocate_share_handle(myenv);
	if(handle==NULL){
		kfree(share_obj->framesStorage);
		kfree(share_obj);
		return E_NO_SHARE_HANDLE;
	}
int i;


for(i=0;i<NAMELEN-1&&shareName[i]!='\0';i++)
	handle->name[i]=shareName[i];

handle->name[i]='\0';
handle->ID=share_obj->ID;
	share_obj->handle=handle;

uint32 num_of_pages=ROUNDUP(size,PAGE_SIZE)/PAGE_SIZE;
int X;
uint32 va=(uint32)virtual_address;
uint8 failed=0;

for(X=0;X<num_of_pages;X++){
	uint32 current_va=va+(X*PAGE_SIZE);
	struct FrameInfo* frame=NULL;

	int alloc_result=allocate_frame(&frame);
	if(alloc_result!=0){
		failed=1;
		break;
	}

	uint32 permissions=PERM_USER;
if(isWritable)
	permissions |= PERM_WRITEABLE;

	int map=map_frame(myenv->env_page_directory, frame, current_va, permissions);
if(map != 0){
	free_frame(frame);
	failed=1;
			break;
}
share_obj->framesStorage[X]=frame;
}
if(failed){
	int j;
	for(j=0;j<X;j++)
		unmap_frame(myenv->env_page_directory,va+(j*PAGE_SIZE));
	
	free_share_handle(myenv,handle);
		kfree(share_obj->framesStorage);
		kfree(share_obj);
		return E_NO_SHARE;


}

acquire_kspinlock(&myenv->shareHandles.handleslock);

LIST_INSERT_TAIL(&myenv->shareHandles.share_handles_list,handle);

release_kspinlock(&myenv->shareHandles.handleslock);

acquire_kspinlock(&AllShares.shareslock);

LIST_INSERT_TAIL(&AllShares.shares_list,share_obj);

release_kspinlock(&AllShares.shareslock);

return share_obj->ID;
}

//==============================
// [3] Get Info of Share Object:
//==============================
int get_share_info(int32 ownerID, char* shareName, int *size)
{
	//TODO: [PROJECT'26.IM#6] SHARED MEMORY - [2] get_share_info
	//Your code is here
	//Comment the following line
	struct Share* shared_obj=NULL;
	*size=0;

	struct Env* myenv=NULL;
	if(envid2env(ownerID,&myenv,0)!=0)
		return E_SHARED_MEM_NOT_EXISTS;

	int share_id=find_share(ownerID,shareName);
	if(share_id==E_SHARED_MEM_NOT_EXISTS	){
		return E_SHARED_MEM_NOT_EXISTS;
	}


	acquire_kspinlock(&AllShares.shareslock);
	LIST_FOREACH(shared_obj,&AllShares.shares_list,Share){
	if(shared_obj->ID==share_id){
		*size=shared_obj->size;
		release_kspinlock(&AllShares.shareslock);
		return share_id;
	}
		}

	release_kspinlock(&AllShares.shareslock);
		return E_SHARED_MEM_NOT_EXISTS;
}

//======================
// [4] Get Share Object:
//======================
int get_shared_object(int shareID, void* virtual_address)
{
	//TODO: [PROJECT'26.IM#6] SHARED MEMORY - [6] get_shared_object
	//Your code is here
	//Comment the following line


	struct Env* myenv = get_cpu_proc();//The calling environment
	uint32 share_obj_va=shareID|0x80000000;
	struct Share* share_obj =(struct Share*)share_obj_va;
	acquire_kspinlock(&AllShares.shareslock);
		if(share_obj->ID!=shareID){
			release_kspinlock(&AllShares.shareslock);
			return E_SHARED_MEM_NOT_EXISTS;
		}
	

	int permissions=PERM_USER;
	if(share_obj->isWritable==1)
		permissions=PERM_USER|PERM_WRITEABLE;

	int num_of_frames=ROUNDUP(share_obj->size,PAGE_SIZE)/PAGE_SIZE;
	struct FrameInfo** frames=share_obj->framesStorage;

uint32 va=(uint32)virtual_address;

for(int i=0;i<num_of_frames;i++){
	map_frame(myenv->env_page_directory,frames[i],va,permissions);
	va+=PAGE_SIZE;
}
share_obj->references++;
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
void free_share(struct Share* ptrShare)
{
	//TODO: [PROJECT'26.BONUS#4] EXIT #2 - [4] free_share
	//Your code is here
	//Comment the following line
	panic("free_share() is not implemented yet...!!");
}

//=========================
// [2] Free Share Object:
//=========================
int delete_shared_object(struct Env* e, int shareID, void *startVA)
{
	//TODO: [PROJECT'26.BONUS#4] EXIT #2 - [5] delete_shared_object
	//Your code is here
	//Comment the following line
	panic("delete_shared_object() is not implemented yet...!!");
}
