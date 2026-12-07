/*
 * ipc.c

 */
#include <inc/syscall.h>
#include <inc/lib.h>


/********************/
/*User IPC Functions*/
/********************/

int ipc_create_data_message(uint8 *data, uint16 length, struct Message * msg)
{
	//TODO: [PROJECT'26.IM#4] IPC#1 - [1] ipc_create_data_message
	if ( msg == NULL || data ==NULL || length == 0 || length > MSG_MAX_SIZE)
		// BA CHECK EN EL LENGTH MSH AKBAR AW EN FE ASLN MSG
	{
		return E_MB_INV_MSG;

	}

	// ba initialize el msg type w length
	msg->type=MSG_DATA;
	msg->length=length;

	int i = 0;
	while(i<length){

		msg->data[i]=data[i];
		i++;

	}
	 while (i<MSG_MAX_SIZE){
		 msg->data[i]=0;
		 i++;
	 }

	//Note: msg is a return param (passed by reference)

	return 0;
}

int ipc_send(uint32 destMailboxHandle, struct Message *msg)
{
	//TODO: [PROJECT'26.IM#4] IPC#1 - [4] ipc_send
    if(msg == NULL ||msg->length > MSG_MAX_SIZE ){
    	return E_MB_OPER_FAILED;
    }
	if(msg->type == MSG_DATA)
	{
		if(msg->length == 0 ||msg->length > MSG_MAX_SIZE)
			{
			return E_MB_OPER_FAILED;
		    }
	}
	else if(msg->type!=MSG_NULL &&
			msg->type!=MSG_SEND_INV_MB &&
			msg->type!=MSG_RCV_INV_MB) {
		return E_MB_OPER_FAILED;

	}
if(msg->senderID!=sys_getenvid()){
	return E_MB_OPER_FAILED;

}
int x = sys_ipc_send(destMailboxHandle, msg);
if(x==0) {
	return 0;
}
else{
	panic("THERE IS AN ERROR WITH IPC_SEND!!!");
}
}

int ipc_receive(uint32 srcMailboxHandle, struct Message *msg)
{
	//TODO: [PROJECT'26.IM#4] IPC#1 - [6] ipc_receive
if (msg==NULL){
	return E_MB_OPER_FAILED;
}
if (msg->length > MSG_MAX_SIZE){
	return E_MB_OPER_FAILED;
}
if(msg-> receiverID != sys_getenvid() && msg->receiverID !=UINT_MAX){
	return E_MB_OPER_FAILED; //bataaked en el msg gayaly ana aw broadcast
}
int x =sys_ipc_receive(srcMailboxHandle,msg); //de function betkhaly kernel y receive el msg / law handle el hanst2bl meno =0 kda da local
//pointer msg da beyshwer ala makan hanhot fe el msg w x da natiget elfunc(0/1)

if(x!=0){
	panic("ERROR in ipc_receive!!!");
}
else{
	return 0;
}
}

int ipc_broadcast(uint32 destMailboxHandle, struct Message *msg)
{
	//TODO: [PROJECT'26.IM#5] IPC#2 - [6] ipc_broadcast
	//Your code is here
	//Comment the following line
	//panic("ipc_broadcast() is not implemented yet...!!");

	//hcheck ala lengt btaaha

	if(msg==NULL || msg->length>MSG_MAX_SIZE){
		return E_MB_OPER_FAILED;
	}
	//hcheck ala l ysend w yreceive

	if(msg->senderID!=myEnv->env_id || msg->receiverID !=UINT_MAX){
		return E_MB_OPER_FAILED;
	}
	//hnady ala kernel
	int resulttt= sys_ipc_broadcast(destMailboxHandle,msg);
	if(resulttt<0){
		panic("failed");
	}
	return resulttt;


}

/******************************************************************************/
//TODO: [PROJECT'26.IM#5] IPC#2 - [0] GIVEN FUNCTIONS
int ipc_create_mailbox(char *mailboxName)
{
	//panic("not implemented yet!");
	//1. If env list of handles is full, print error message and return E_MB_OPER_FAILED
	if (LIST_SIZE(&(myEnv->mailboxHandles.mailbox_handles_list)) == MB_MAX_HANDLES)
	{
		cprintf_colored(TEXT_ERROR_CLR, "[%d] run out of mailbox handles! can't create more\n", myEnv->env_id);
		return E_MB_OPER_FAILED;
	}
	//2. Call sys_ipc_create_mailbox()
	int ret = sys_ipc_create_mailbox(mailboxName);
	//3. If it returns error, return E_MB_OPER_FAILED. Else, return the value (i.e. mailboxHandle)
	if (ret < 0) return E_MB_OPER_FAILED;
	return ret;
}
int ipc_delete_mailbox(uint32 mailboxHandle)
{
	//panic("not implemented yet!");
	//1. Call sys_ipc_delete_mailbox()
	int ret = sys_ipc_delete_mailbox(mailboxHandle);
	//2. If it returns error, return E_MB_OPER_FAILED. Else, return 0
	if (ret < 0) return E_MB_OPER_FAILED;
	return 0;
}
int ipc_connect(uint32 ownerID, char *mailboxName, uint8 connectType)
{
	//panic("not implemented yet!");
	//1. If type = MB_OWNER, print error message and return E_MB_OPER_FAILED
	if (connectType == MB_OWNER)
	{
		cprintf_colored(TEXT_ERROR_CLR, "[%d] is already the owner of %x mailbox! can't connect to it\n", myEnv->env_id, mailboxName);
		return E_MB_OPER_FAILED;
	}
	//2. If env list of handles is full, print error message and return E_MB_OPER_FAILED
	if (LIST_SIZE(&(myEnv->mailboxHandles.mailbox_handles_list)) == MB_MAX_HANDLES)
	{
		cprintf_colored(TEXT_ERROR_CLR, "[%d] run out of mailbox handles! can't connect more\n", myEnv->env_id);
		return E_MB_OPER_FAILED;
	}
	//3. Call sys_ipc_connect()
	int ret = sys_ipc_connect(ownerID, mailboxName, connectType);
	//4. If it returns error, return E_MB_OPER_FAILED. Else, return the value (i.e. mailboxHandle)
	if (ret < 0) return E_MB_OPER_FAILED;
		return ret;
}

int ipc_disconnect(uint32 mailboxHandle)
{
	//panic("not implemented yet!");
	//1. Call sys_ipc_disconnect()
	int ret = sys_ipc_disconnect(mailboxHandle);
	//2. If it returns error, return E_MB_OPER_FAILED. Else, return 0
	if (ret < 0) return E_MB_OPER_FAILED;
	return 0;
}
/******************************************************************************/

/***********************/
/*User IPC System Calls*/
/***********************/
int sys_ipc_connect(uint32 ownerID, char *mailboxName, uint8 type)
{
	return syscall(SYS_ipc_connect, ownerID, (uint32)mailboxName, (uint32)type, 0, 0);
}
int sys_ipc_disconnect(uint32 mailboxHandle)
{
	return syscall(SYS_ipc_disconnect, mailboxHandle, 0, 0, 0, 0);
}
int sys_ipc_create_mailbox(char *mailboxName)
{
	return syscall(SYS_ipc_create_mailbox, (uint32)mailboxName, 0, 0, 0, 0);
}
int sys_ipc_delete_mailbox(uint32 mailboxHandle)
{
	return syscall(SYS_ipc_delete_mailbox, mailboxHandle, 0, 0, 0, 0);
}
int sys_ipc_send(uint32 destMailboxHandle, struct Message *msg)
{
	return syscall(SYS_ipc_send, destMailboxHandle, (uint32)msg, 0, 0, 0);
}
int sys_ipc_receive(uint32 srcMailboxHandle, struct Message *msg)
{
	return syscall(SYS_ipc_receive, srcMailboxHandle, (uint32)msg, 0, 0, 0);
}
int sys_ipc_broadcast(uint32 destMailboxHandle, struct Message *msg)
{
	return syscall(SYS_ipc_broadcast, destMailboxHandle, (uint32)msg, 0, 0, 0);
}
