/*
 * ipc.c
 *
 *  Created on: Sep 28, 2026
 *      Author: HP
 */
#include <kern/ipc/ipc.h>
#include <inc/error.h>
#include <kern/cpu/cpu.h>
#include <kern/proc/user_environment.h>
#include <inc/queue.h>
#include <kern/mem/kheap.h>


//==================================================================================//
//============================== GIVEN FUNCTIONS ===================================//
//==================================================================================//
/******************************************************************************/
//TODO: [PROJECT'26.IM#5] IPC#2 - [0] GIVEN FUNCTIONS
//=============================
// [1] Allocate MailboxHandle:
//=============================
//Allocate MailboxHandle object from the local storage of the given env
//Return:
//	a) if found: new MailboxHandle object
//	b) else: NULL
struct MailboxHandle* allocate_mailbox_handle(struct Env* e)
{
	struct MailboxHandle* handle = LIST_FIRST(&(e->__fmbhl__));
	if (handle == NULL) return NULL;
	LIST_REMOVE(&(e->__fmbhl__), handle);
	return handle;
}
//===========================
// [2] Free MailboxHandle:
//===========================
//Free MailboxHandle object by adding it to the local storage of the given env
void free_mailbox_handle(struct Env* e, struct MailboxHandle* mailboxHandle)
{
	if (mailboxHandle == NULL) return ;
	memset(mailboxHandle, 0, sizeof(struct MailboxHandle));
	LIST_INSERT_HEAD(&(e->__fmbhl__), mailboxHandle);
}
/******************************************************************************/

//=====================================================================================//
//============================== REQUIRED FUNCTIONS ===================================//
//=====================================================================================//

/**********************/
/*Kernel IPC Functions*/
/**********************/
int ipc_create_env_mailbox(struct Env *e, uint32 mailboxSize)
{
	//TODO: [PROJECT'26.IM#4] IPC#1 - [2] ipc_create_env_mailbox
	//Your code is here
	//Comment the following line
	//warn("Not Implemented Yet!");
	//Note: this function already called in initialize_environment(...)

	// Book Enough Memory to structure mailbox Using kmalloc Function
	struct Mailbox *mb = kmalloc(sizeof( struct Mailbox ));
	if(mb == NULL)
		return E_NO_MEM;
	// Set initial Data of Mailbox
	memset(mb, 0, sizeof( struct Mailbox ));
	mb->ownerID = e->env_id;
	mb->msgsCnt = 0;
	mb->msgsMaxCnt = mailboxSize;
	LIST_INIT( &mb->messages );
	// Create Sender/Receiver of Channel
	init_channel(&mb->blockedSenders , "BlockSender");
	init_channel(&mb->blockedReceivers, "BlockReceiver");
	// Create Spin Lock to protect Mailbox
	init_kspinlock(&mb->lk, "mailbox_lock");
	// Connect Between Environment and Mailbox
	e->myMailBox = mb;

	return 0;
}
int ipc_delete_env_mailbox(struct Env *e)
{
	//TODO: [PROJECT'26.IM#4] IPC#1 - [3] ipc_delete_env_mailbox
	//Your code is here
	//Comment the following line
	//panic("ipc_delete_env_mailbox() is not implemented yet...!!");

    struct Mailbox *mb = e->myMailBox;

    if (mb == NULL)
        return 0;

    // 1. Destroy All Messages In The Mailbox
    acquire_kspinlock(&mb->lk);

    while (!LIST_EMPTY(&mb->messages))
    {
        struct Message *msg = LIST_FIRST(&mb->messages);

        LIST_REMOVE(&mb->messages, msg);
        kfree(msg);
    }

    mb->msgsCnt = 0;

    release_kspinlock(&mb->lk);

    // 2. Notify All Blocked Senders
    struct Env *sender;

    LIST_FOREACH(sender, &mb->blockedSenders.queue, Env)
    {
        struct Message msg = {0};

        msg.senderID = mb->ownerID;
        msg.receiverID = sender->env_id;
        msg.type = MSG_SEND_INV_MB;
        msg.length = 0;

        sys_ipc_send(0, &msg);
    }

    // 3. Wake Up All Blocked Senders
    wakeup_all(&mb->blockedSenders);

    // 4. Reset Mailbox Members
    mb->ownerID = 0;
    mb->msgsMaxCnt = 0;

    memset(mb->name, 0, sizeof(mb->name));
    memset(mb->senders, 0, sizeof(mb->senders));
    memset(mb->receivers, 0, sizeof(mb->receivers));

    // 5. Delete Mailbox Object
    e->myMailBox = NULL;
    kfree(mb);

    return 0;

}
int ipc_get_mailbox(uint32 mailboxHandle, struct Mailbox **mb, uint8 connectType)
{
	//TODO: [PROJECT'26.IM#5] IPC#2 - [5] ipc_get_mailbox
	//Your code is here
	//Comment the following line
	//panic("ipc_get_mailbox() is not implemented yet...!!");

	/* Get a pointer to the mailbox object using the info from the given handle
	 * "mb" is a return param (passed by reference)
	 */
	struct Env *env = get_cpu_proc();

	// set the MSB
	uint32 handle_address = mailboxHandle | 0x80000000;

	acquire_kspinlock(&env->mailboxHandles.handleslock);
	struct MailboxHandle *search, *mailboxhandle = NULL;
	LIST_FOREACH(search, &env->mailboxHandles.mailbox_handles_list, MailboxHandle)
	{
		if((uint32)search == handle_address)
		{
			mailboxhandle = search;
			break;
		}
	}

	// not exist
	if(mailboxhandle == NULL)
	{
		release_kspinlock(&env->mailboxHandles.handleslock);
		return E_MB_NOT_EXIST;
	}

	// get main box
	struct Mailbox *mailbox = (struct Mailbox *)mailboxhandle->mailboxVA;
	release_kspinlock(&env->mailboxHandles.handleslock);
	// validate owner == current process
	if(connectType == MB_OWNER)
	{
		if(mailbox->ownerID != env->env_id)
		{
			return E_MB_INV_OWNER;
		}
	}

	// else Registered senders or receivers
	else
	{
		uint32 *connection;
		uint32 size_of_array;
		if(connectType == MB_SENDER)
		{
			connection = mailbox->senders;
			size_of_array = MB_MAX_SENDERS;
		}
		else if(connectType == MB_RECEIVER)
		{
			connection = mailbox->receivers;
			size_of_array = MB_MAX_RECEIVERS;
		}
		else
		{
			return E_MB_INV_REQUEST;
		}


		int found = 0;


		if(mailbox->ownerID == env->env_id)
		{
			found = 1;
		}
		else
		{
			acquire_kspinlock(&mailbox->lk);
			for(uint32 i = 0; i < size_of_array; i++)
			{
				// compare the ID's
				if(connection[i] == env->env_id)
				{
					found = 1;
					break;
				}
			}
			release_kspinlock(&mailbox->lk);
		}

		// process not registered
		if(found == 0)
		{
			return E_MB_INV_REQUEST;
		}
	}

	// Success
	*mb = mailbox;
	return 0;
}

/*************************/
/*Kernel IPC System Calls*/
/*************************/
int sys_ipc_send(uint32 destMailboxHandle, struct Message *msg)
{
	//TODO: [PROJECT'26.IM#4] IPC#1 - [5] sys_ipc_send
	//Your code is here
	//Comment the following line
	//panic("sys_ipc_send() is not implemented yet...!!");

    struct Mailbox *mb = NULL;
    struct Env *currentEnv = get_cpu_proc();

    if(msg == NULL)
        return E_MB_INV_REQUEST;

    if(destMailboxHandle == 0)
    {
        struct Env *receiverEnv;

        if(envid2env(msg->receiverID, &receiverEnv, 0) < 0)
            return E_MB_NOT_EXIST;

        mb = receiverEnv->myMailBox;
    }
    else
    {
        int ret = ipc_get_mailbox(destMailboxHandle, &mb, MB_SENDER);

        if(ret < 0)
            return ret;
    }

    if(mb == NULL)
        return E_MB_NOT_EXIST;

    acquire_kspinlock(&mb->lk);

    while(mb->msgsCnt >= mb->msgsMaxCnt)
    {
        sleep(&mb->blockedSenders, &mb->lk);
    }

    if(msg->type == MSG_DATA && msg->length > MSG_MAX_SIZE)
    {
        release_kspinlock(&mb->lk);
        return E_MB_INV_REQUEST;
    }

    struct Message *newMsg = kmalloc(sizeof(struct Message));

    if(newMsg == NULL)
    {
        release_kspinlock(&mb->lk);
        return E_NO_MEM;
    }

    memset(newMsg, 0, sizeof(struct Message));

    newMsg->senderID = currentEnv->env_id;
    newMsg->receiverID = msg->receiverID;
    newMsg->type = msg->type;

    if(msg->type == MSG_DATA)
    {
        newMsg->length = msg->length;

        for(int i = 0; i < msg->length; i++)
        {
            newMsg->data[i] = msg->data[i];
        }
    }

    LIST_INSERT_TAIL(&mb->messages, newMsg);
    mb->msgsCnt++;

    wakeup_one(&mb->blockedReceivers);

    release_kspinlock(&mb->lk);

    return 0;
}
int sys_ipc_receive(uint32 srcMailboxHandle, struct Message *msg)
{
	//TODO: [PROJECT'26.IM#4] IPC#1 - [7] sys_ipc_receive
	//Your code is here
	//Comment the following line
	//panic("sys_ipc_receive() is not implemented yet...!!");

    struct Mailbox *mb = NULL;
    struct Env *currentEnv = get_cpu_proc();

    if(msg == NULL)
        return E_MB_INV_REQUEST;

    if(srcMailboxHandle == 0)
    {
        struct Env *receiverEnv;

        if(envid2env(msg->receiverID, &receiverEnv, 0) < 0)
            return E_MB_NOT_EXIST;

        mb = receiverEnv->myMailBox;
    }
    else
    {
        int ret = ipc_get_mailbox(srcMailboxHandle, &mb, MB_RECEIVER);

        if(ret < 0)
            return ret;
    }

    if(mb == NULL)
        return E_MB_NOT_EXIST;

    acquire_kspinlock(&mb->lk);

    while(mb->msgsCnt <= 0)
    {
        sleep(&mb->blockedReceivers, &mb->lk);
    }

    struct Message *newMsg = LIST_FIRST(&mb->messages);

    LIST_REMOVE(&mb->messages, newMsg);
    mb->msgsCnt--;

    msg->senderID = newMsg->senderID;
    msg->receiverID = newMsg->receiverID;
    msg->type = newMsg->type;
    msg->length = 0;

    if(newMsg->type == MSG_DATA)
    {
        msg->length = newMsg->length;

        for(int i = 0; i < newMsg->length; i++)
        {
            msg->data[i] = newMsg->data[i];
        }
    }

    kfree(newMsg);

    if(mb->msgsCnt == 0)
        wakeup_all(&mb->blockedSenders);
    else
        wakeup_one(&mb->blockedSenders);

    release_kspinlock(&mb->lk);

    return 0;

}

struct kspinlock mailbox_list_lock;
int sys_ipc_create_mailbox(char *mailboxName)
{
	//TODO: [PROJECT'26.IM#5] IPC#2 - [1] sys_ipc_create_mailbox
	//Your code is here
	//Comment the following line
	//panic("sys_ipc_create_mailbox() is not implemented yet...!!");
	struct Env *env = get_cpu_proc();

	int num_of_allocated_mailboxes = 0;

	// check if already exist
	// get an empty entry in the mail box list
	acquire_kspinlock(&mailbox_list_lock);
	struct Mailbox *search = NULL;
	LIST_FOREACH(search, &mailbox_list, Mailbox)
	{
		// already exist
		if(search->ownerID == env->env_id && strcmp(search->name, mailboxName) == 0)
		{
			release_kspinlock(&mailbox_list_lock);
			return E_MB_EXIST;
		}
		// number of allocated
		num_of_allocated_mailboxes++;
	}

	// the mailbox list is full
	if(num_of_allocated_mailboxes >= MB_MAX_LIST_SIZE)
	{
		release_kspinlock(&mailbox_list_lock);
		return E_MB_LIST_FULL;
	}

	// no space
	struct Mailbox *mailbox = kmalloc(sizeof(struct Mailbox));
	if(mailbox == NULL)
	{
		release_kspinlock(&mailbox_list_lock);
		return E_NO_MEM;
	}

	// get an handle for the mailbox
	acquire_kspinlock(&env->mailboxHandles.handleslock);
	struct MailboxHandle *mailbox_handle = allocate_mailbox_handle(env);
	if(mailbox_handle == NULL)
	{
		kfree(mailbox);
		release_kspinlock(&env->mailboxHandles.handleslock);
		release_kspinlock(&mailbox_list_lock);
		return E_MB_HANDLES_FULL;
	}

	// Initialize the fields of mailbox
	memset(mailbox, 0, sizeof(struct Mailbox));
	mailbox->ownerID = env->env_id;
	mailbox->msgsMaxCnt = MB_MAX_MESSAGES;
	strncpy(mailbox->name, mailboxName, NAMELEN - 1);
	LIST_INIT(&mailbox->messages);
	init_channel(&mailbox->blockedSenders, "senders");
	init_channel(&mailbox->blockedReceivers, "receivers");
	init_kspinlock(&mailbox->lk, "mailbox");
	LIST_INSERT_HEAD(&mailbox_list, mailbox);

	// Initialize the fields of mailbox handle
	mailbox_handle->mailboxVA = (uint32)mailbox;
	mailbox_handle->connectionType = MB_OWNER;
	LIST_INSERT_HEAD(&env->mailboxHandles.mailbox_handles_list, mailbox_handle);
	release_kspinlock(&env->mailboxHandles.handleslock);
	release_kspinlock(&mailbox_list_lock);


	int address = (int)((uint32)mailbox_handle & 0x7FFFFFFF);
	return address;

}

int sys_ipc_delete_mailbox(uint32 mailboxHandle)
{
	//TODO: [PROJECT'26.IM#5] IPC#2 - [2] sys_ipc_delete_mailbox
	//Your code is here
	//Comment the following line
	//panic("sys_ipc_delete_mailbox() is not implemented yet...!!");
	struct Env *env = get_cpu_proc();
	struct Mailbox *mailbox = NULL;
	int ret = ipc_get_mailbox(mailboxHandle, &mailbox, MB_OWNER);


	if(ret != 0)
	{
		return ret;
	}

	acquire_kspinlock(&mailbox_list_lock);
	acquire_kspinlock(&mailbox->lk);

	// Destroy all messages
	struct Message *message = NULL;

	while(1 == 1)
	{
		message = LIST_FIRST(&mailbox->messages);
		if(message == NULL)
		{
			break;
		}
		LIST_REMOVE(&mailbox->messages, message);
		kfree(message);
	}
	mailbox->msgsCnt = 0;

	// Unregister senders
	for(int i = 0; i < MB_MAX_SENDERS; i++)
	{
		if(mailbox->senders[i] != 0)
		{
			struct Env *sender_env = NULL;
			int status = envid2env(mailbox->senders[i], &sender_env, 0);

			if(status != 0 || sender_env == NULL)
			{
				continue;
			}

			acquire_kspinlock(&sender_env->mailboxHandles.handleslock);
			struct MailboxHandle *mailbox_handle = NULL;

			LIST_FOREACH(mailbox_handle, &sender_env->mailboxHandles.mailbox_handles_list, MailboxHandle)
			{
				if(mailbox_handle->mailboxVA == (uint32)mailbox)
				{
					LIST_REMOVE(&sender_env->mailboxHandles.mailbox_handles_list, mailbox_handle);
					free_mailbox_handle(sender_env, mailbox_handle);
					break;
				}
			}
			release_kspinlock(&sender_env->mailboxHandles.handleslock);
		}
		mailbox->senders[i] = 0;
	}

	// destroy all receivers
	for(int i = 0; i < MB_MAX_RECEIVERS; i++)
	{
		if(mailbox->receivers[i] != 0)
		{
			struct Env *receiver_env = NULL;
			int status = envid2env(mailbox->receivers[i], &receiver_env, 0);

			if(status != 0 || receiver_env == NULL)
			{
				continue;
			}

			acquire_kspinlock(&receiver_env->mailboxHandles.handleslock);
			struct MailboxHandle *mailbox_handle = NULL;

			LIST_FOREACH(mailbox_handle, &receiver_env->mailboxHandles.mailbox_handles_list, MailboxHandle)
			{
				if(mailbox_handle->mailboxVA == (uint32) mailbox)
				{
					LIST_REMOVE(&receiver_env->mailboxHandles.mailbox_handles_list, mailbox_handle);
					free_mailbox_handle(receiver_env, mailbox_handle);
					break;
				}
			}
			release_kspinlock(&receiver_env->mailboxHandles.handleslock);
		}
		mailbox->receivers[i] = 0;
	}

	// send MSG_SEND_INV_MB to blocked senders
	struct Env *blocked_sender_env = NULL;
	LIST_FOREACH(blocked_sender_env, &mailbox->blockedSenders.queue, Env)
	{
		struct Mailbox *blocked_mailbox = blocked_sender_env->myMailBox;
		if(blocked_mailbox == NULL)
		{
			continue;
		}

		struct Message *msg = kmalloc(sizeof(struct Message));
		if(msg == NULL)
		{
			continue;
		}

		msg->senderID = 0;
		msg->receiverID = blocked_sender_env->env_id;
		msg->length = 0;
		msg->type = MSG_SEND_INV_MB;

		acquire_kspinlock(&blocked_mailbox->lk);
		LIST_INSERT_TAIL(&blocked_mailbox->messages, msg);
		blocked_mailbox->msgsCnt++;
		release_kspinlock(&blocked_mailbox->lk);
	}

	// send MSG_RCV_INV_MB to blocked senders
	struct Env *blocked_receiver_env = NULL;
	LIST_FOREACH(blocked_receiver_env, &mailbox->blockedReceivers.queue, Env)
	{
		struct Mailbox *blocked_mailbox = blocked_receiver_env->myMailBox;
		if(blocked_mailbox == NULL)
		{
			continue;
		}

		struct Message *msg = kmalloc(sizeof(struct Message));
		if(msg == NULL)
		{
			continue;
		}

		msg->senderID = 0;
		msg->receiverID = blocked_receiver_env->env_id;
		msg->length = 0;
		msg->type = MSG_RCV_INV_MB;

		acquire_kspinlock(&blocked_mailbox->lk);
		LIST_INSERT_TAIL(&blocked_mailbox->messages, msg);
		blocked_mailbox->msgsCnt++;
		release_kspinlock(&blocked_mailbox->lk);
	}

	// Awake all blocked sender and receiver
	wakeup_all(&mailbox->blockedSenders);
	wakeup_all(&mailbox->blockedReceivers);

	LIST_REMOVE(&mailbox_list, mailbox);

	release_kspinlock(&mailbox->lk);
	release_kspinlock(&mailbox_list_lock);

	// remove the handle of the owner
	acquire_kspinlock(&env->mailboxHandles.handleslock);
	struct MailboxHandle *h;
	LIST_FOREACH(h, &env->mailboxHandles.mailbox_handles_list, MailboxHandle)
	{
		if(h->mailboxVA == (uint32)mailbox)
		{
			LIST_REMOVE(&env->mailboxHandles.mailbox_handles_list, h);
			free_mailbox_handle(env, h);
			break;
		}
	}
	release_kspinlock(&env->mailboxHandles.handleslock);
	// reset the fields
	memset(mailbox, 0, sizeof(struct Mailbox));
	kfree(mailbox);
	return 0;
}

int sys_ipc_connect(uint32 ownerID, char *mailboxName, uint8 connectType)
{
	//TODO: [PROJECT'26.IM#5] IPC#2 - [3] sys_ipc_connect
	//Your code is here
	//Comment the following line
	//panic("sys_ipc_connect() is not implemented yet...!!");

	struct Env *env = get_cpu_proc();

	struct Mailbox *mailbox = NULL;
	struct Mailbox *search = NULL;

	// search for the mailbox
	acquire_kspinlock(&mailbox_list_lock);
	LIST_FOREACH(search, &mailbox_list, Mailbox)
	{
		if(search->ownerID == ownerID && strcmp(search->name, mailboxName) == 0)
		{
			mailbox = search;
			break;
		}
	}
	release_kspinlock(&mailbox_list_lock);

	// there is no mailbox with the given Meta data
	if(mailbox == NULL)
	{
		return E_MB_NOT_EXIST;
	}

	// the connector == owner
	if(mailbox->ownerID == env->env_id)
	{
		return E_MB_INV_REQUEST;
	}

	// check the connection type (sender or receiver)
	uint32 *connection;
	uint32 size_of_array;
	if(connectType == MB_SENDER)
	{
		connection = mailbox->senders;
		size_of_array = MB_MAX_SENDERS;
	}
	else if(connectType == MB_RECEIVER)
	{
		connection = mailbox->receivers;
		size_of_array = MB_MAX_RECEIVERS;
	}
	else
	{
		return E_MB_INV_REQUEST;
	}

	// connect
	acquire_kspinlock(&mailbox->lk);

	// Check if the environment is already connected as a sender
	for(uint32 i = 0; i < MB_MAX_SENDERS; i++)
	{
	    if(mailbox->senders[i] == env->env_id)
	    {
	        release_kspinlock(&mailbox->lk);
	        return E_MB_ENV_CONNECTED;
	    }
	}

	// Check if the environment is already connected as a receiver
	for(uint32 i = 0; i < MB_MAX_RECEIVERS; i++)
	{
	    if(mailbox->receivers[i] == env->env_id)
	    {
	        release_kspinlock(&mailbox->lk);
	        return E_MB_ENV_CONNECTED;
	    }
	}

	// Find the first free index in the requested array
	int first_free_index = -1;

	for(uint32 i = 0; i < size_of_array; i++)
	{
	    if(connection[i] == 0)
	    {
	        first_free_index = (int)i;
	        break;
	    }
	}

	// Check if the array is full
	if(first_free_index == -1)
	{
	    release_kspinlock(&mailbox->lk);
	    return E_MB_INV_REQUEST;
	}

	// Allocate the entry
	connection[first_free_index] = env->env_id;
	release_kspinlock(&mailbox->lk);

	// Register mailbox handle
	acquire_kspinlock(&env->mailboxHandles.handleslock);
	struct MailboxHandle *mailboxhandle = allocate_mailbox_handle(env);

	// the mailbox handle list is full
	if(mailboxhandle == NULL)
	{
		release_kspinlock(&env->mailboxHandles.handleslock);
		// remove the entry connection
		acquire_kspinlock(&mailbox->lk);
		connection[first_free_index] = 0;
		release_kspinlock(&mailbox->lk);
		return E_MB_HANDLES_FULL;
	}

	mailboxhandle->connectionType = connectType;
	mailboxhandle->mailboxVA = (uint32)mailbox;

	LIST_INSERT_HEAD(&env->mailboxHandles.mailbox_handles_list, mailboxhandle);
	release_kspinlock(&env->mailboxHandles.handleslock);

	// virtual address
	int address = ((uint32)mailboxhandle & 0x7FFFFFFF);
	return address;
}

int sys_ipc_disconnect(uint32 mailboxHandle)
{
	//TODO: [PROJECT'26.IM#5] IPC#2 - [4] sys_ipc_disconnect
	//Your code is here
	//Comment the following line
	//panic("sys_ipc_disconnect() is not implemented yet...!!");

	struct Env *env = get_cpu_proc();

	// set the MSB
	uint32 handle_address = mailboxHandle | 0x80000000;

	acquire_kspinlock(&env->mailboxHandles.handleslock);
	struct MailboxHandle *search = NULL;
	struct MailboxHandle *mailboxhandle = NULL;

	LIST_FOREACH(search, &env->mailboxHandles.mailbox_handles_list, MailboxHandle)
	{
		if((uint32)search == handle_address)
		{
			mailboxhandle = search;
			break;
		}
	}

	// not exist
	if(mailboxhandle == NULL)
	{
		release_kspinlock(&env->mailboxHandles.handleslock);
		return E_MB_NOT_EXIST;
	}

	uint8 connection_type = mailboxhandle->connectionType;
	release_kspinlock(&env->mailboxHandles.handleslock);

	if(connection_type == MB_OWNER)
	{
		return E_MB_INV_REQUEST;
	}

	struct Mailbox *mailbox = NULL;

	int ret = ipc_get_mailbox(mailboxHandle, &mailbox, connection_type);

	if(ret != 0)
	{
		return ret;
	}

	uint32 *connection;
	uint32 size_of_array;

	if(connection_type == MB_SENDER)
	{
		connection = mailbox->senders;
		size_of_array = MB_MAX_SENDERS;
	}
	else if(connection_type == MB_RECEIVER)
	{
		connection = mailbox->receivers;
		size_of_array = MB_MAX_RECEIVERS;
	}
	else
	{
		return E_MB_INV_REQUEST;
	}

	// set the entry
	acquire_kspinlock(&mailbox->lk);
	for(int i = 0; i < size_of_array; i++)
	{
		if(connection[i] == env->env_id)
		{
			connection[i] = 0;
			break;
		}
	}

	release_kspinlock(&mailbox->lk);

	acquire_kspinlock(&env->mailboxHandles.handleslock);
	// remove the entry
	LIST_REMOVE(&env->mailboxHandles.mailbox_handles_list, mailboxhandle);
	// remove the object
	free_mailbox_handle(env, mailboxhandle);
	release_kspinlock(&env->mailboxHandles.handleslock);

	return 0;
}

int sys_ipc_broadcast(uint32 destMailboxHandle, struct Message *msg)
{
	//TODO: [PROJECT'26.IM#5] IPC#2 - [7] sys_ipc_broadcast
	//Your code is here
	//Comment the following line
	//panic("sys_ipc_broadcast() is not implemented yet...!!");

	// sender process
	struct Env *env = get_cpu_proc();

	struct Mailbox *mailbox = NULL;
	int ret = ipc_get_mailbox(destMailboxHandle, &mailbox, MB_SENDER);

	if(ret != 0)
	{
		return ret;
	}

	int num_of_failed = 0;
	for(int i = 0; i < MB_MAX_RECEIVERS; i++)
	{
		// receiver process id
		struct Env *receiver_process = NULL;
		uint32 receiver_id = mailbox->receivers[i];

		// empty slot
		if(receiver_id == 0)
		{
			continue;
		}

		int status = envid2env(receiver_id, &receiver_process, 0);

		// no process or it has no mailbox
		if(status != 0 || receiver_process == NULL || receiver_process->myMailBox == NULL)
		{
			num_of_failed++;
			continue;
		}

		// process mailbox
		struct Mailbox *receiver_mailbox = receiver_process->myMailBox;

		struct Message *message = kmalloc(sizeof(struct Message));


		// no space
		if(message == NULL)
		{
			num_of_failed++;
			continue;
		}

		message->senderID = env->env_id;
		message->receiverID = receiver_id;
		message->length = msg->length;
		message->type = msg->type;
		memcpy(message->data, msg->data, msg->length);

		acquire_kspinlock(&receiver_mailbox->lk);
		if(receiver_mailbox->msgsCnt >= receiver_mailbox->msgsMaxCnt)
		{
			release_kspinlock(&receiver_mailbox->lk);
			kfree(message);
			num_of_failed++;
			continue;
		}

		// insert the message
		LIST_INSERT_TAIL(&receiver_mailbox->messages, message);
		receiver_mailbox->msgsCnt++;

		if(!LIST_EMPTY(&receiver_mailbox->blockedReceivers.queue))
		{
			wakeup_one(&receiver_mailbox->blockedReceivers);
		}
		release_kspinlock(&receiver_mailbox->lk);
	}
	return num_of_failed;
}
