/*
 * ipc.c
 *
 *  Created on: Sep 28, 2026
 *      Author: HP
 */
#include <kern/ipc/ipc.h>
#include<inc/error.h>
#include<kern/mem/kheap.h>
#include<kern/proc/user_environment.h>
#include<kern/cpu/cpu.h>
#include <kern/cpu/sched.h>
struct kspinlock mailboxlistlock;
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
if(e==NULL || mailboxSize==0|| mailboxSize> MB_MAX_MESSAGES){
	return E_MB_INV_REQUEST;
}

	struct Mailbox *newMailbox = kmalloc(sizeof(struct Mailbox)); // ben allocate memomry using function kmalloc lelmailbox w size mm function sizeof
if (newMailbox==NULL){

	return E_NO_MEM;
}
//de el information betaat el newMailbox

newMailbox->ownerID = e->env_id;
newMailbox->name[0] = '\0';
newMailbox->msgsCnt = 0 ;
newMailbox->msgsMaxCnt=mailboxSize;

LIST_INIT(&(newMailbox->messages)); // bamel initialization lel list el hahot feha msgs gwa mailbox


int i =0;
while (i<MB_MAX_SENDERS){
	newMailbox->senders[i]=0;
	i++;
}

i=0;
while(i<MB_MAX_RECEIVERS){
	newMailbox->receivers[i]=0;
	i++;
}

init_channel(&(newMailbox->blockedSenders), "Blocked Senders"); //ben initialize channel nekhtar elblocked , nesamy el esm da shakl el function
init_channel(&(newMailbox->blockedReceivers), "Blocked Receivers"); //ben initialize channel nekhtar elblocked , nesamy el esm da shakl el function
init_kspinlock(&(newMailbox->lk), "Mailbox lock"); // zy el tanyen bs b function tanya

acquire_kspinlock(&mailboxlistlock);

e->myMailBox = newMailbox; // benwsalo bel env

release_kspinlock(&mailboxlistlock);
return 0;
}
int ipc_delete_env_mailbox(struct Env *e)
{
	//TODO: [PROJECT'26.IM#4] IPC#1 - [3] ipc_delete_env_mailbox

	if (e==NULL){
		return E_MB_NOT_EXIST;
	}

	acquire_kspinlock(&mailboxlistlock);

	struct Mailbox *mb = e->myMailBox; // mb da pointer beyshawer ala ailbox beta3 process e

	// de step 1 han destroy all messages

	if(mb == NULL) // beta2ked en el mailbox mawgod asln wla no
	{
		release_kspinlock(&mailboxlistlock);
		return E_MB_NOT_EXIST;
	}

	acquire_kspinlock(&mb->lk);

	acquire_kspinlock(&ProcessQueues.qlock);

	if(!LIST_EMPTY(&(mb->blockedReceivers.queue))) // tol ma ellist msh fadya
	{
		release_kspinlock(&ProcessQueues.qlock);
		release_kspinlock(&mb->lk);
		release_kspinlock(&mailboxlistlock);

		return E_MB_NOT_EXIST;

	}

	struct MessagesList done; // haamel list temprory lel notifications bataaked mnha en kolo etaamlo allocation abl el delete

	LIST_INIT(&done);

	int x=0;
	// step 1 haghz alert lel blocked process
    struct Env * Sender=LIST_FIRST(&(mb->blockedSenders.queue)); // pointer beyshawer ala awl process el blocked laken mailbox beyshawer ala msgbox

    while (Sender!=NULL) {

      // tol ma el pointer la2y process hanfdal neb3at alert

    	struct Mailbox *SenderMailBox = Sender->myMailBox; // bageb elmailbox beta3 el sender aashan el alert yetb3tlo fel mailbox beta3o

    	if (SenderMailBox==NULL || SenderMailBox == mb){ // bataaked eno fe mailbox w eno msh nafs elhamsaho
    	x= E_MB_INV_REQUEST;
    	break;
    }

    	struct Message *NEWMSG = kmalloc(sizeof(struct Message)); // bahgez memory lel msg elgdeda

    	if (NEWMSG==NULL){

    		x= E_NO_MEM;

    		break;

    	}
    			NEWMSG->type=MSG_SEND_INV_MB;
    			NEWMSG->receiverID=Sender->env_id; // el receiver hwa hwa el blocked sender
    			NEWMSG->senderID=e->env_id; // el sender hwa hwa el saheb elmailbox el hanmsaho
    			NEWMSG->length=0;

    			int i =0 ;
    			while(i<MSG_MAX_SIZE)
    			{
    				NEWMSG->data[i]=0;
    				i++;
    			}
    			LIST_INSERT_TAIL(&done, NEWMSG); // badkhl elmsgs bs mn el akher aashan el msgs tet2ry bel tarteb
    			Sender=LIST_NEXT(Sender); // handkhhol ala process el baadha

    		}
	release_kspinlock(&ProcessQueues.qlock);
	release_kspinlock(&mb->lk);

	//bataaked en kol el senders aando makan lel notificaion
	struct Message *NEWMSG;
	if(x==0){

     NEWMSG=LIST_FIRST(&done);
     while(NEWMSG!=NULL){
    	 	 Sender=NULL;
    	 	 if(envid2env(NEWMSG->receiverID,&Sender,0) <0
    	 			 || Sender==NULL || Sender->myMailBox==NULL){
    	 		 x=E_MB_INV_REQUEST;
    	 		 break;
    	 	 }

    	 	 struct Mailbox*SenderMailBox=Sender->myMailBox;
    	 	 acquire_kspinlock(&SenderMailBox->lk);
    	 	 if(SenderMailBox->msgsCnt >= SenderMailBox->msgsMaxCnt){
    	 		 x=E_MB_OPER_FAILED;
    	 	 }
    	 	 release_kspinlock(&SenderMailBox->lk);
    	 	 if(x!=0){
    	 		 break;
    	 	 }
    	 	 NEWMSG=LIST_NEXT(NEWMSG);
     }

	}


    if(x!=0){

    	// law allocation fe moshkela hanmsah el notification w msh ah delete mailbox
    	while(!LIST_EMPTY(&done)){
    	NEWMSG=LIST_FIRST(&done);
    		LIST_REMOVE(&done,NEWMSG);
    		kfree(NEWMSG);
    	}

    	release_kspinlock(&mailboxlistlock);
    	return x;
    }

    // han destroy all messages
    acquire_kspinlock(&mb->lk);

    while(!LIST_EMPTY(&(mb->messages))){
    	struct Message *msg=LIST_FIRST(&(mb->messages)); // pointr beyshawer ala awl msg gwa ellist
    LIST_REMOVE(&(mb->messages),msg); // hashelmsg mn el list
    kfree(msg); // bafady maknha mn el memory
    mb->msgsCnt--; // ba2lel el aadad
    }

  release_kspinlock(&mb->lk);


 // hbaat alert lel blocked senders
    	while(!LIST_EMPTY(&done))
    	{
    		NEWMSG= LIST_FIRST(&done); // bageb el notification el kont gahztha
    		Sender=NULL;
    		envid2env(NEWMSG->receiverID,&Sender,0);
    		struct Mailbox *SenderMailBox=Sender->myMailBox;
    		acquire_kspinlock(&SenderMailBox->lk);

    		LIST_REMOVE(&done,NEWMSG); // bashelha mn el temptoty list el konta aamlha
    		LIST_INSERT_TAIL(&(SenderMailBox->messages),NEWMSG); // badkhlha fel akher fel mailbox betaa el sender
    		SenderMailBox->msgsCnt++;

    		acquire_kspinlock(&ProcessQueues.qlock);

    		wakeup_one(&(SenderMailBox->blockedReceivers)); // basahy el blocked receivers

    		release_kspinlock(&ProcessQueues.qlock);
    		release_kspinlock(&SenderMailBox->lk);
    	}
    	// Step  hasahy kol elblocked senders w w amsah el address elawl

		acquire_kspinlock(&mb->lk);

    	e->myMailBox=NULL;

		acquire_kspinlock(&ProcessQueues.qlock);

    	wakeup_all(&(mb->blockedSenders));

		release_kspinlock(&ProcessQueues.qlock);

    	// step  ha reset members of mailbox elhamnsaho
    	mb->ownerID=0;
    	mb->name[0]='\0';
    	mb->msgsCnt=0;
    	mb->msgsMaxCnt=0;

    	for(int i=0; i < MB_MAX_SENDERS;i++) // bamsah kol elsendersid fel mailbox beta3 el process el hanmsaha
    	{
    		mb->senders[i]=0;
    	}


    	for(int i=0; i < MB_MAX_RECEIVERS;i++) // bamsah kol elreceiversid fel mailbox beta3 el process el hanmsaha
    	    	{
    	    		mb->receivers[i]=0;
    	    	}

      // step 5 delete ba elmailbox akheran
		release_kspinlock(&mb->lk);

    	kfree(mb);    // bamsah el memory
    	release_kspinlock(&mailboxlistlock);
    	return 0;
    }


int ipc_get_mailbox(uint32 mailboxHandle, struct Mailbox **mb,uint8 connectType)
{
	//TODO: [PROJECT'26.IM#5] IPC#2 - [5] ipc_get_mailbox
	//Your code is here
	//Comment the following line
	//panic("ipc_get_mailbox() is not implemented yet...!!");

	/* Get mailbox object using the info from the given handle
	 * "mb" is a return param (passed by reference)
	 */
	//bcheck hwa mwgood fy list wala laa
	if(mb==NULL){
		return E_MB_INV_REQUEST;
	}
	*mb=NULL;
	struct Env *e = get_cpu_proc();
	if(e==NULL)return E_MB_NOT_EXIST;

	uint32 expectedhandlerrr = mailboxHandle | 0x80000000;
	struct MailboxHandle *currrenttt = NULL;
	for(currrenttt = LIST_FIRST(&e->mailboxHandles.mailbox_handles_list);currrenttt != NULL ; currrenttt= LIST_NEXT(currrenttt))
	{
		if((uint32)currrenttt  == expectedhandlerrr){
			break;
		}
	}
	if(currrenttt == NULL){
			return E_MB_NOT_EXIST;
		}
	if(connectType!=MB_OWNER && connectType != MB_SENDER && connectType !=MB_RECEIVER){
			return E_MB_INV_REQUEST;
		}

	//HNGET CORR mailbox mn handler
	struct Mailbox *mbptr = (struct Mailbox *)(currrenttt->mailboxVA);
	if(mbptr == NULL){
		return E_MB_NOT_EXIST;
	}
	//h3ml validation
	if(connectType == MB_OWNER){
		if(mbptr->ownerID != (uint32)e->env_id){
			return E_MB_INV_OWNER;
		}
	}
	else if (connectType == MB_SENDER){
		int found =mbptr->ownerID == (uint32)e->env_id;
		if(!found){
		for(int i = 0; i<MB_MAX_SENDERS; i++){
			if(mbptr->senders[i] == (uint32)e->env_id){
				found =1;
				break;
			}
			}
		}
		if(!found){
			return E_MB_INV_REQUEST;
		}
	}
	else if (connectType == MB_RECEIVER){
			int found =mbptr->ownerID == (uint32)e->env_id;
			if(!found){
			for(int i = 0; i<MB_MAX_RECEIVERS; i++){
				if(mbptr->receivers[i] == (uint32)e->env_id){
					found =1;
					break;
				}
			}
			}
			if(!found){
				return E_MB_INV_REQUEST;
			}
		}
	else
	{
		return E_MB_INV_REQUEST;
	}

	*mb = mbptr;
	return 0;


}
/*************************/
/*Kernel IPC System Calls*/
/*************************/
int sys_ipc_send(uint32 destMailboxHandle, struct Message *msg)
{
		//TODO: [PROJECT'26.IM#4] IPC#1 - [5] sys_ipc_send
		// bataaked en el msg mawgoda asln
		if(msg==NULL)
		{
			return E_MB_INV_REQUEST;
		}
		// law feha data bataaked en length mazbot
		if(msg->type==MSG_DATA){
			if(msg->length==0 || msg->length>MSG_MAX_SIZE){
				return E_MB_INV_REQUEST;
			}
		}

		struct Env*caller=get_cpu_proc();
		if(caller==NULL){
			return E_MB_INV_REQUEST;
		}

		struct Mailbox *mb =NULL; // pointer beyshawer ala elmailbox el habaatlha
	    int Blockedd=0;

	while(1) // yaani while true
		{
		mb=NULL;
acquire_kspinlock(&mailboxlistlock);

		//LOCAL mailbox
		//step 1 hangeb address receiver enviroment w nkhazeno fe Envdestt w hankhzen hwa fail wla la fe x
	    if(destMailboxHandle==0){
	    	struct Env* Envdestt = NULL;
	    	int x = envid2env(msg->receiverID, &Envdestt,0);

	    	if(x!=0 || Envdestt==NULL){
	    		release_kspinlock(&mailboxlistlock);
if(Blockedd==1){
	return 0;
}
return E_MB_NOT_EXIST;
	    	}
	    	mb = Envdestt->myMailBox; // mb da pointer no3o Mailbox khalena ydkhol gwa el env w gwa ba el env fe struct el hwa myMailbox fa kda hwa beyshawer aaleh
	    }
	    	//PUBLIC mailbox

	    	else {

	    		acquire_kspinlock(&caller->mailboxHandles.handleslock);

	    		int x = ipc_get_mailbox(destMailboxHandle,&mb, MB_SENDER);

	    		release_kspinlock(&caller->mailboxHandles.handleslock);

	    		//el func htakhzen 3enwan public mailox fel mb w terga3 hwa fail wla la fe ret
	            if(x!=0){
	            	release_kspinlock(&mailboxlistlock);
	            	if(Blockedd == 1 && x == E_MB_NOT_EXIST)
	            		return 0;
	            	return x;
	            }
	    	}


	    if(mb==NULL){
	    	// CHECK mailbox mawgoda wla la
	    	release_kspinlock(&mailboxlistlock);
	    	if(Blockedd == 1 && destMailboxHandle ==0 ){	    		// law local mailbox mamsoh w sender kan nayem

	    		return 0;
	    	}

	    		return E_MB_NOT_EXIST;
	    }

	    acquire_kspinlock(&mb->lk);//block lel mailbox nafso
    	release_kspinlock(&mailboxlistlock);




	    if(mb->msgsCnt < mb->msgsMaxCnt){
	    	break; // bey check fe makan fel memory wla la
	    }
	    //law mafesh makan haynam

	    Blockedd=1;

	    acquire_kspinlock(&ProcessQueues.qlock);
	    release_kspinlock(&mb->lk);
	    sleep(&(mb->blockedSenders),&ProcessQueues.qlock);
	    // lama yesha hangeb mailbox mn elawl ba
	   release_kspinlock(&ProcessQueues.qlock);

	    	}

	//step 4 han allocate makan l msg gdeda
	struct Message *NMsg= kmalloc(sizeof(struct Message));

	if(NMsg==NULL){
		release_kspinlock(&mb->lk);
		return E_NO_MEM;
	}
	// hann2el header mn el msg el aslya lel msg elgdeda
	NMsg->senderID=msg->senderID;
	NMsg->receiverID=msg->receiverID;
	NMsg->type=msg->type;

	NMsg->length = 0; // leh ba aashan law mafehahs data
	if(msg->type==MSG_DATA){
		NMsg->length=msg->length; // tb law tel3 leha length hann2lo mn el msg el aslya ba
	}
	for (int i =0; i<MSG_MAX_SIZE;i++)
	{
		if(i<NMsg->length){
			// han2el data mn el msg el aslya ba
			NMsg->data[i]=msg->data[i];
		}
		else{
			// gher kda ba yaaani mafesh data fa hasafar el array data
			NMsg->data[i]=0;
		}
	}
	LIST_INSERT_TAIL(&(mb->messages), NMsg); // hadkhl el msg el gdeda bs mn wara l odam aashan yet2ro bel tarteb
	mb->msgsCnt++;

	acquire_kspinlock(&ProcessQueues.qlock);

	wakeup_one(&(mb->blockedReceivers)); // bashy el reciver law kan mstany msg
	release_kspinlock(&ProcessQueues.qlock); // khalsna fa hanseb el lock ba
	release_kspinlock(&mb->lk); // khalsna fa hanseb el lock ba

	return 0;
	}

int sys_ipc_receive(uint32 srcMailboxHandle, struct Message *msg)
{
	//TODO: [PROJECT'26.IM#4] IPC#1 - [7] sys_ipc_receive
	if(msg==NULL){
		// bataked en fe msg
		return E_MB_INV_REQUEST;
	}
	struct Env *EnvSource=get_cpu_proc();
	if(EnvSource==NULL){
		return E_MB_NOT_EXIST;
	}

	struct Mailbox*mb=NULL;
	int Blockedd =0;

	while(1){
		mb=NULL;
		acquire_kspinlock(&mailboxlistlock);

		//local mailbox
		if(srcMailboxHandle==0){

			mb=EnvSource->myMailBox; //bageb mailbox betaa receiver

		}
		//public mailbox
		else{

			acquire_kspinlock(&EnvSource->mailboxHandles.handleslock);
			int x = ipc_get_mailbox(srcMailboxHandle , &mb , MB_RECEIVER);
			release_kspinlock(&EnvSource->mailboxHandles.handleslock);

			if(x!=0){
				release_kspinlock(&mailboxlistlock);
				if(Blockedd == 1 && x == E_MB_NOT_EXIST)
					return 0;

				return x;
			}
		}
		if(mb==NULL)
		{
			release_kspinlock(&mailboxlistlock);
// baatked en mailbox mawgod
			return E_MB_NOT_EXIST;

		}

		acquire_kspinlock(&mb->lk);
		release_kspinlock(&mailboxlistlock);


		if(mb->msgsCnt>0){
			break; // law asln fe messages hakhrog bara el loop
		}
		Blockedd=1;
		acquire_kspinlock(&ProcessQueues.qlock);

		release_kspinlock(&mb->lk);

		// law mailbox fadya reveiver haynam
		sleep(&(mb->blockedReceivers),&ProcessQueues.qlock);

		// lama yesha neegb el mailbox
		release_kspinlock(&ProcessQueues.qlock);

	}
	//hageb awl msg felmailbox

	struct Message *RecMsg = LIST_FIRST(&(mb->messages));
	if (RecMsg==NULL)
	{
		release_kspinlock(&mb->lk);
		return E_MB_NOT_EXIST;

	}
	//Hashel el msg mn ellist
	LIST_REMOVE(&(mb->messages),RecMsg);
	// ha2lel aadadhom
	mb->msgsCnt--;
	acquire_kspinlock(&ProcessQueues.qlock);

	if(mb->msgsCnt==0){
		// law kan akher msg shelnha fa hansahy kol el senders
		wakeup_all(&(mb->blockedSenders));

	}
	else{
		// law lesa fe msgs hamsahy sender wahed
		wakeup_one(&(mb->blockedSenders));
	}
	release_kspinlock(&ProcessQueues.qlock);

	if(RecMsg->type == MSG_DATA)
	{
		if(RecMsg->length==0 || RecMsg->length > MSG_MAX_SIZE)
		{
			kfree(RecMsg);
			release_kspinlock(&mb->lk);
			return E_MB_INV_REQUEST;

		}
	}
	// han2el elheader eldata elfe mn el kernel msg lel usermsg
	msg->senderID=RecMsg->senderID;
	msg->receiverID=RecMsg->receiverID;
	msg->type=RecMsg->type;
	 msg->length =0; // law mafesh data length hyakon zero

	 if (RecMsg->type== MSG_DATA){
		 msg->length=RecMsg->length;

	 }
	 int i =0;
	 //han2el el data elactual
	 while (i<msg->length)
	 {
		 msg->data[i]=RecMsg->data[i];
		 i++;
	 }
	 // hasfar ba2y eldata array garbage
	 while (i<MSG_MAX_SIZE)
	 {
		 msg->data[i]=0;
		 i++;
	 }

kfree(RecMsg); // khalst copy fa hamsah mn kernel
// w haseb el lock
release_kspinlock(&mb->lk);
return 0;
}


int sys_ipc_create_mailbox(char *mailboxName)
{
	//bakhod el lock abl m access el shared mailbox w handles   //bst5dm a global lock 34an n protect the IPC and access the mailboxes, message queues, and handles safely.

	struct Env *e = get_cpu_proc();

	if(mailboxName == NULL || e == NULL||strlen(mailboxName) >=NAMELEN){
		return E_MB_INV_REQUEST;
	}
	//TODO: [PROJECT'26.IM#5] IPC#2 - [1] sys_ipc_create_mailbox
	//Your code is here
	//Comment the following line
	//panic("sys_ipc_create_mailbox() is not implemented yet...!!");
	//check mailbox exist or not
	acquire_kspinlock(&mailboxlistlock);
	struct Mailbox *mb;
	for(mb = LIST_FIRST(&mailbox_list); mb != NULL; mb = LIST_NEXT(mb)){
		if(strcmp(mb->name,mailboxName) == 0 && mb->ownerID == e->env_id){
			release_kspinlock(&mailboxlistlock);
			return E_MB_EXIST;
		}
	}
    //check list is full or not
	if(LIST_SIZE(&mailbox_list)>=MB_MAX_LIST_SIZE){
		release_kspinlock(&mailboxlistlock);
		return E_MB_LIST_FULL;
	}
    acquire_kspinlock(&e->mailboxHandles.handleslock);
	//check there is space in handle or not
	if(LIST_SIZE(&e->mailboxHandles.mailbox_handles_list)>=MB_MAX_HANDLES){
		release_kspinlock(&e->mailboxHandles.handleslock);
		release_kspinlock(&mailboxlistlock);
		return E_MB_HANDLES_FULL;
	}
//h3ml new mailbox

	struct Mailbox *new_mb = kmalloc(sizeof(struct Mailbox));
	if(new_mb == NULL){
		release_kspinlock(&e->mailboxHandles.handleslock);
		release_kspinlock(&mailboxlistlock);		return E_NO_MEM;
	}

	//h3ml new handler
	struct MailboxHandle *new_handd = allocate_mailbox_handle(e);
	if(new_handd == NULL){
		kfree(new_mb);
		release_kspinlock(&e->mailboxHandles.handleslock);
		release_kspinlock(&mailboxlistlock);
		return E_NO_MEM;
	}
	//h initialize l fields
	new_mb->ownerID = e->env_id;
	strcpy(new_mb->name,mailboxName);
	LIST_INIT(&new_mb->messages);
	new_mb->msgsCnt = 0;
	for(int i = 0; i < MB_MAX_SENDERS; i++){
		new_mb->senders[i] = 0;
	}
	for(int i = 0; i < MB_MAX_RECEIVERS; i++){
			new_mb->receivers[i] = 0;
		}
	new_mb->msgsMaxCnt = MB_MAX_MESSAGES;
	init_channel(&new_mb->blockedSenders,"blockSenders");
	init_channel(&new_mb->blockedReceivers,"blockReceivers");
	init_kspinlock(&new_mb->lk,"maibox_lock");

	//initiales field of neww handlerr

    new_handd->mailboxVA = (uint32)new_mb;
	new_handd->connectionType = MB_OWNER;

	//ADD TO CORRESPONDING LIST BT3THOM
	LIST_INSERT_HEAD(&mailbox_list, new_mb);
	LIST_INSERT_HEAD(&e->mailboxHandles.mailbox_handles_list,new_handd);
	release_kspinlock(&e->mailboxHandles.handleslock);
	release_kspinlock(&mailboxlistlock);
	 return (int)((uint32)new_handd & 0x7FFFFFFF);
}

int sys_ipc_delete_mailbox(uint32 mailboxHandle)
{
	//TODO: [PROJECT'26.IM#5] IPC#2 - [2] sys_ipc_delete_mailbox
	//Your code is here
	//Comment the following line
	//panic("sys_ipc_delete_mailbox() is not implemented yet...!!");

	//hangeeb ptr llmailbox bestkhdam handle
	struct Env *ownerr=get_cpu_proc();
	//hageeb owner
	if(ownerr== NULL){
		return E_MB_NOT_EXIST;
	}
	acquire_kspinlock(&mailboxlistlock);
	acquire_kspinlock(&ownerr->mailboxHandles.handleslock);

	struct Mailbox *mb=NULL;
	int returnnn = ipc_get_mailbox(mailboxHandle,&mb,MB_OWNER);
	release_kspinlock(&ownerr->mailboxHandles.handleslock);
	if(returnnn<0){
		release_kspinlock(&mailboxlistlock);
		return returnnn;
	}
	if(mb ==NULL){
		release_kspinlock(&mailboxlistlock);
		return E_MB_NOT_EXIST;
	}

	//ht2ked en el maibox mwgood felgloball list
	struct Mailbox *current=LIST_FIRST(&mailbox_list);
while(current!=NULL && current !=mb){
	current=LIST_NEXT(current);
}
if(current ==NULL){
release_kspinlock(&mailboxlistlock);
return E_MB_NOT_EXIST;
}
//hahgz message llb locked proceess
struct MessagesList done;
LIST_INIT(&done);//h3ml list m02kta
struct Env *e = NULL;
struct Message *mmm;
uint32 myidd=ownerr->env_id;
int x=0;
acquire_kspinlock(&mb->lk);
acquire_kspinlock(&ProcessQueues.qlock);//3shan hnlf ala blocked queues
//hahgz message ll blocked senders
for(e = LIST_FIRST(&mb->blockedSenders.queue); e!= NULL; e = LIST_NEXT(e)){
	if(e->myMailBox==NULL||e->myMailBox==mb){
		x=E_MB_INV_REQUEST;
		break;
	}
	mmm=kmalloc(sizeof(struct Message));
	if(mmm==NULL){
		x=E_NO_MEM;
		break;
	}
	mmm->senderID = myidd;
	mmm->receiverID = e->env_id;
	mmm->type = MSG_SEND_INV_MB;
	mmm->length = 0;
	int i=0;
	while(i<MSG_MAX_SIZE){
		mmm->data[i]=0;
		i++;
	}
	LIST_INSERT_TAIL(&done,mmm);

}
//hahgz messages ll blocked receivers
if(x==0){
for(e = LIST_FIRST(&mb->blockedReceivers.queue); e!= NULL; e = LIST_NEXT(e)){
	if(e->myMailBox==NULL||e->myMailBox==mb){
		x=E_MB_INV_REQUEST;
		break;
	}
	mmm=kmalloc(sizeof(struct Message));
	if(mmm==NULL){
		x=E_NO_MEM;
		break;
	}
	mmm->senderID = myidd;
	mmm->receiverID = e->env_id;
	mmm->type = MSG_RCV_INV_MB;
	mmm->length = 0;
	int i=0;
	while(i<MSG_MAX_SIZE){
		mmm->data[i]=0;
		i++;
	}
	LIST_INSERT_TAIL(&done,mmm);

}

}

release_kspinlock(&ProcessQueues.qlock);
release_kspinlock(&mb->lk);

//hatakd en fy mkan ll notf
if(x==0){
	mmm=LIST_FIRST(&done);
	while(mmm!=NULL){
		e=NULL;
		if(envid2env(mmm->receiverID,&e,0)<0||e==NULL||e->myMailBox==NULL){
			x=E_MB_INV_REQUEST;
			break;
		}

		struct Mailbox*local=e->myMailBox;
		acquire_kspinlock(&local->lk);
		if(local->msgsCnt>=local->msgsMaxCnt){
			x=E_MB_OPER_FAILED;
		}
		release_kspinlock(&local->lk);
		if(x!=0){
			break;
		}
		mmm=LIST_NEXT(mmm);
	}
}

//law fy moshkela hamsah temp list msh mailbox

if(x!=0){
	while(!LIST_EMPTY(&done)){
		mmm=LIST_FIRST(&done);
		LIST_REMOVE(&done,mmm);
		kfree(mmm);
	}

	release_kspinlock(&mailboxlistlock);
	return x;

}

		//destroy all messages w afadeeehaa
acquire_kspinlock(&mb->lk);

		struct Message *msg;
		while((msg = LIST_FIRST(&mb->messages)) != NULL)
		{
			LIST_REMOVE(&mb->messages, msg);
			kfree(msg);
		}
		mb->msgsCnt = 0;
		release_kspinlock(&mb->lk);
		//hdisconnect kol mtsgleen sender w receiver
		struct MailboxHandle *h = NULL;

		for(int i =0; i< MB_MAX_SENDERS; i++){
			if(mb->senders[i] == 0) continue;
			e=NULL;
			if(envid2env(mb->senders[i], &e,0)<0||e == NULL) continue;

		acquire_kspinlock(&e->mailboxHandles.handleslock);

		for(h = LIST_FIRST(&e->mailboxHandles.mailbox_handles_list); h!= NULL ; h= LIST_NEXT(h)){
			if(h->mailboxVA == (uint32)mb){
			LIST_REMOVE(&e->mailboxHandles.mailbox_handles_list,h);
			free_mailbox_handle(e,h);
				break;
			}
		}
		release_kspinlock(&e->mailboxHandles.handleslock);
		}
		for(int i =0; i< MB_MAX_RECEIVERS; i++){
				if(mb->receivers[i] == 0) continue;
				e=NULL;
				if(envid2env(mb->receivers[i], &e,0)<0||e == NULL) continue;
				acquire_kspinlock(&e->mailboxHandles.handleslock);

			for(h = LIST_FIRST(&e->mailboxHandles.mailbox_handles_list); h!= NULL ; h= LIST_NEXT(h)){
				if(h->mailboxVA == (uint32)mb){
				LIST_REMOVE(&e->mailboxHandles.mailbox_handles_list,h);
				free_mailbox_handle(e,h);
					break;
				}
			}
			release_kspinlock(&e->mailboxHandles.handleslock);
		}



//hbaat messages all blocked senders w receirversssss mn one el amaltha
while(!LIST_EMPTY(&done)){
	mmm=LIST_FIRST(&done);
	e=NULL;
	envid2env(mmm->receiverID,&e,0);
	struct Mailbox*local=e->myMailBox;
	acquire_kspinlock(&local->lk);
	LIST_REMOVE(&done,mmm);
	LIST_INSERT_TAIL(&local->messages,mmm);
	local->msgsCnt++;
	acquire_kspinlock(&ProcessQueues.qlock);
	wakeup_one(&local->blockedReceivers);
	release_kspinlock(&ProcessQueues.qlock);
	release_kspinlock(&local->lk);
}

		//hshy blocked senders w receivvv
acquire_kspinlock(&mb->lk);
acquire_kspinlock(&ProcessQueues.qlock);

		wakeup_all(&mb->blockedSenders);
		wakeup_all(&mb->blockedReceivers);
		release_kspinlock(&ProcessQueues.qlock);
		release_kspinlock(&mb->lk);

		struct Env *owner = get_cpu_proc();
		struct MailboxHandle *oh;
		acquire_kspinlock(&owner->mailboxHandles.handleslock);
			for (oh = LIST_FIRST(&owner->mailboxHandles.mailbox_handles_list); oh != NULL; oh = LIST_NEXT(oh))
				{
				    if (oh->mailboxVA == (uint32)mb)
				    {
				        LIST_REMOVE(&owner->mailboxHandles.mailbox_handles_list, oh);
				        free_mailbox_handle(owner, oh);
				        break;
				    }
				}
			release_kspinlock(&owner->mailboxHandles.handleslock);
		//remove w reset w deletee
			acquire_kspinlock(&mb->lk);
		LIST_REMOVE(&mailbox_list, mb);
		mb->ownerID =0;
		mb->msgsCnt =0;
		mb->msgsMaxCnt=0;
		mb->name[0] ='\0';
		//hsafrhom abl free
		for(int idx=0;idx<MB_MAX_SENDERS;idx++){
			mb->senders[idx]=0;
		}
		for(int idx=0;idx<MB_MAX_RECEIVERS;idx++){
					mb->receivers[idx]=0;
				}
		release_kspinlock(&mb->lk);
		kfree(mb);
		release_kspinlock(&mailboxlistlock);
		return 0 ;

}

int sys_ipc_connect(uint32 ownerID, char *mailboxName, uint8 connectType)
{
	struct Env *e = get_cpu_proc();
	//bakhod el lock abl m access el shared mailbox w handles

		if(mailboxName == NULL || get_cpu_proc() == NULL||strlen(mailboxName) >=NAMELEN){
			return E_MB_INV_REQUEST;
		}
		acquire_kspinlock(&mailboxlistlock);
	//TODO: [PROJECT'26.IM#5] IPC#2 - [3] sys_ipc_connect
	//Your code is here
	//Comment the following line
	//panic("sys_ipc_connect() is not implemented yet...!!");


	//hdwar ala mailbox w law msh mwgoood hrga3 error

	struct Mailbox *mb;
		for(mb = LIST_FIRST(&mailbox_list); mb != NULL; mb = LIST_NEXT(mb)){
		if(mb->ownerID == ownerID && strcmp(mb->name,mailboxName)==0){
			break;
		}

		}
	if(mb == NULL){
		release_kspinlock(&mailboxlistlock);
		return E_MB_NOT_EXIST;
	}
	//hahot env fy fy array mailbox W handlee


	//law hwa owner ybaa request mlhash lazma

	if(mb->ownerID  == (uint32)e->env_id){
		release_kspinlock(&mailboxlistlock);
		return E_MB_INV_REQUEST;
	}
	if(connectType !=MB_RECEIVER && connectType != MB_SENDER){
		release_kspinlock(&mailboxlistlock);
		return E_MB_INV_REQUEST;
	}
	acquire_kspinlock(&e->mailboxHandles.handleslock);
	if(LIST_SIZE(&e->mailboxHandles.mailbox_handles_list)>=MB_MAX_HANDLES){
		release_kspinlock(&e->mailboxHandles.handleslock);
		release_kspinlock(&mailboxlistlock);
		return E_MB_HANDLES_FULL;
	}
     struct MailboxHandle *h;
	for (h = LIST_FIRST(&e->mailboxHandles.mailbox_handles_list); h != NULL; h = LIST_NEXT(h))
	    if (h->mailboxVA == (uint32)mb){
			release_kspinlock(&e->mailboxHandles.handleslock);
	    	release_kspinlock(&mailboxlistlock);
	        return E_MB_ENV_CONNECTED;
	    }
	acquire_kspinlock(& mb->lk);
	int added=0;
	if(connectType == MB_RECEIVER){
	for(int i =0; i< MB_MAX_RECEIVERS; i++){
		if(mb->receivers[i] == 0){
			mb->receivers[i] = (uint32)e->env_id;
			added=1;
			break;
		}
	}
	}

	else if(connectType == MB_SENDER){
	for(int i =0; i< MB_MAX_SENDERS; i++){
		if(mb->senders[i] == 0){
				mb->senders[i] = (uint32)e->env_id;
				added=1;
				break;
			}
		}
	}
	if(!added){
		release_kspinlock(&mb->lk);
		release_kspinlock(&e->mailboxHandles.handleslock);
		release_kspinlock(&mailboxlistlock);
		return E_MB_OPER_FAILED;
	}
struct MailboxHandle *handgdeedaa = allocate_mailbox_handle(e);
if(handgdeedaa == NULL){
if(connectType == MB_RECEIVER){
for(int i=0;i<MB_MAX_RECEIVERS;i++)
if(mb->receivers[i] == (uint32)e->env_id){
	mb->receivers[i] =0;
	break;
	}
}
	else{
	for(int i=0;i<MB_MAX_SENDERS;i++)
	if(mb->senders[i] == (uint32)e->env_id){
		mb->senders[i] =0;
		break;
		}
	}
		release_kspinlock(&mb->lk);
		release_kspinlock(&e->mailboxHandles.handleslock);
		release_kspinlock(&mailboxlistlock);
	return E_NO_MEM;
	}
		handgdeedaa->mailboxVA =(uint32)mb;
		handgdeedaa->connectionType = connectType;
		LIST_INSERT_HEAD(&e->mailboxHandles.mailbox_handles_list, handgdeedaa);
		release_kspinlock(&mb->lk);
		release_kspinlock(&e->mailboxHandles.handleslock);
		release_kspinlock(&mailboxlistlock);
		return(int)((uint32)handgdeedaa & 0X7FFFFFFF);

}

int sys_ipc_disconnect(uint32 mailboxHandle)
{
	//bakhod lock abl m access el shared mailbox


	//TODO: [PROJECT'26.IM#5] IPC#2 - [4] sys_ipc_disconnect
	//Your code is here
	//Comment the following line
	//panic("sys_ipc_disconnect() is not implemented yet...!!");


	//hangeeb ptr llmailbox bestkhdam handle

		struct Mailbox *mb = NULL;
		struct Env *e = get_cpu_proc();
		struct MailboxHandle *target =NULL;
		struct MailboxHandle *h;
		uint8 conntype=0;
		uint32 expectedHandle =mailboxHandle |0x80000000;
if(e==NULL){
	return E_MB_NOT_EXIST;
}
acquire_kspinlock(&mailboxlistlock);
acquire_kspinlock(&e->mailboxHandles.handleslock);
	for(h=LIST_FIRST(&e->mailboxHandles.mailbox_handles_list);h !=NULL;h=LIST_NEXT(h)){
		if((uint32)h == expectedHandle){
			conntype = h->connectionType;
			target  = h;
			break;
		}
	}
	if(target == NULL){
		release_kspinlock(&e->mailboxHandles.handleslock);
		release_kspinlock(&mailboxlistlock);
		return E_MB_NOT_EXIST;
	}
	if(conntype==MB_OWNER){
		release_kspinlock(&e->mailboxHandles.handleslock);
		release_kspinlock(&mailboxlistlock);
		return E_MB_INV_REQUEST;
	}
	int returnnn =ipc_get_mailbox(mailboxHandle,&mb,conntype);
	if(returnnn < 0){
		release_kspinlock(&e->mailboxHandles.handleslock);
		release_kspinlock(&mailboxlistlock);
		return returnnn;
}
if(mb ==NULL){
	release_kspinlock(&e->mailboxHandles.handleslock);
	release_kspinlock(&mailboxlistlock);
	return E_MB_NOT_EXIST;
}
acquire_kspinlock(&mb->lk);
if(mb->ownerID==e->env_id){
	release_kspinlock(&mb->lk);
	release_kspinlock(&e->mailboxHandles.handleslock);
	release_kspinlock(&mailboxlistlock);
	return E_MB_INV_REQUEST;
}

//hansheel env ala hassab hwa senderr wala receiverr
int found=0;
int i=0;
 if(conntype == MB_RECEIVER){
	for( i=0; i< MB_MAX_RECEIVERS; i++){
		if(mb->receivers[i] == e->env_id){
			mb->receivers[i] = 0;
			found =1;
			break;
		}
	}
 }
	else if(conntype == MB_SENDER){
		for( i=0; i< MB_MAX_SENDERS; i++){
			if(mb->senders[i] == e->env_id){
				mb->senders[i] = 0;
				found =1;
				break;
			}
		}
	}
		else{
			release_kspinlock(&mb->lk);
			release_kspinlock(&e->mailboxHandles.handleslock);
			release_kspinlock(&mailboxlistlock);
			return E_MB_INV_REQUEST;
		}
 if(!found){
	 release_kspinlock(&mb->lk);
	 release_kspinlock(&e->mailboxHandles.handleslock);
	 release_kspinlock(&mailboxlistlock);
	 return E_MB_INV_REQUEST;
 }
LIST_REMOVE(&e->mailboxHandles.mailbox_handles_list,target);
free_mailbox_handle(e,target);
release_kspinlock(&mb->lk);
release_kspinlock(&e->mailboxHandles.handleslock);
release_kspinlock(&mailboxlistlock);
return 0;

}

int sys_ipc_broadcast(uint32 destMailboxHandle, struct Message *msg)
{
	//ba5od el lock abl m acceess


	//TODO: [PROJECT'26.IM#5] IPC#2 - [7] sys_ipc_broadcast
	//Your code is here
	//Comment the following line
	//panic("sys_ipc_broadcast() is not implemented yet...!!");

	//ahngeeb ptr to mbox
	if(msg==NULL){
		return E_MB_INV_MSG;
	}
	struct Env *caller = get_cpu_proc();
	if(caller == NULL ||msg == NULL ||(msg->type==MSG_DATA && (msg->length==0 ||msg->length>MSG_MAX_SIZE))){
		return E_MB_INV_MSG;
	}
	if(msg->senderID != (uint32)caller->env_id){
			return E_MB_INV_MSG;
	}
	if(msg->receiverID != 0xFFFFFFFFU){
		return E_MB_INV_MSG;
	}
	acquire_kspinlock(&mailboxlistlock);
	acquire_kspinlock(&caller->mailboxHandles.handleslock);

	struct Mailbox *mb=NULL;
		int returnnn = ipc_get_mailbox(destMailboxHandle,&mb ,MB_SENDER);
release_kspinlock(&caller->mailboxHandles.handleslock);
		if(returnnn<0){
			release_kspinlock(&mailboxlistlock);

			return returnnn;
		}
		if(mb ==NULL){
			release_kspinlock(&mailboxlistlock);

			return E_MB_NOT_EXIST;
		}


//hnlf ala receivers ll mtsgleen fy mbox
		 int failedmsg=0;
		 struct Env *e=NULL;
		 for( int i =0; i< MB_MAX_RECEIVERS; i++){
		 	if(mb->receivers[i] ==0) continue;
		 	e=NULL;

		 	if(envid2env(mb->receivers[i],&e,0)<0||e==NULL || e->myMailBox ==NULL){
		 		failedmsg++;
		 		continue;

		 	}
		 struct Mailbox *local=e->myMailBox;
		 acquire_kspinlock(&local->lk);
//law malyan hn3mlo ignoring
if(local->msgsCnt>=local->msgsMaxCnt){
	release_kspinlock(&local->lk);

	failedmsg++;
	continue;
}

//hn2l message bdata bt3tha ll msg gdeeda fy kernal


	struct Message *mmm =kmalloc(sizeof(struct Message));
		if(mmm==NULL){
		release_kspinlock(&local->lk);
		failedmsg++;
		continue;
		}
		memset(mmm,0,sizeof(struct Message));
		mmm->senderID = msg->senderID;
		mmm->receiverID = e->env_id;
		mmm->type = msg->type;
		mmm->length = 0;
		if(msg->type==MSG_DATA){
			mmm->length=msg->length;
			memcpy(mmm->data,msg->data,msg->length);

		}
		//hnenque fy local mbox w asheehom
		LIST_INSERT_TAIL(&local->messages,mmm);
		local->msgsCnt++;
		acquire_kspinlock(&ProcessQueues.qlock);
		wakeup_one(&local->blockedReceivers);
		release_kspinlock(&ProcessQueues.qlock);
		release_kspinlock(&local->lk);



		}

 release_kspinlock(&mailboxlistlock);
return failedmsg;
}




