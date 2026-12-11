// usermsg.h

#ifndef USERMSG_H
#define USERMSG_H

enum { MAX_LOCAL_CLIENTS = 2 };

#define MAX_USER_MSG_NAME 12

typedef int (*pfnUserMsgHook)( int localClient, const char* pszName, int iSize, void* pbuf );

typedef struct _UserMsg
{
	int iMsg;
	int iSize;
	char szName[MAX_USER_MSG_NAME];
	struct _UserMsg* next;
	pfnUserMsgHook pfn;
} UserMsg;

#ifdef __cplusplus
extern "C" {
#endif

extern UserMsg* sv_gpUserMsgs, * sv_gpNewUserMsgs;

void CL_InitUserMessages( void );
void CL_ClearUserMessages( int localClient );
void AddNewUserMsg( int localClient );
pfnUserMsgHook HookServerMsg( const char* pszName, pfnUserMsgHook pfn, int localClient );
void DispatchUserMsg( int iMsg, int localClient );
void DispatchDirectUserMsg( const char* pszName, int iSize, void* pBuf, int localClient );

#ifdef __cplusplus
}
#endif

#endif
