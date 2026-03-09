#ifndef USERMSG_H
#define USERMSG_H

enum { MAX_LOCAL_CLIENTS = 2 };

typedef int (*pfnUserMsgHook)( int localClient, const char *name, int size, void *buffer );

#ifdef __cplusplus
extern "C" {
#endif

void CL_InitUserMessages( void );
void CL_ClearUserMessages( int localClient );
void CL_ParseNewUserMsg( int localClient );
pfnUserMsgHook HookServerMsg( const char *name, pfnUserMsgHook function, int localClient );
void DispatchUserMsg( int message, int localClient );
void DispatchDirectUserMsg( const char *name, int size, void *buffer, int localClient );

#ifdef __cplusplus
}
#endif

#endif
