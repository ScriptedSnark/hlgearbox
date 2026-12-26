// pr_dlls.h
#ifndef PR_DLLS_H
#define PR_DLLS_H

typedef struct functiontable_s
{
	unsigned int	pFunction;
	char*	pFunctionName;
} functiontable_t;

typedef struct extensiondll_s
{
	void*	lDLLHandle;
	functiontable_t* functionTable;
	int		functionCount;
} extensiondll_t;

#define MAX_EXT_DLLS		50

extern int g_iextdllMac;
extern extensiondll_t g_rgextdll[MAX_EXT_DLLS];

#endif // PR_DLLS_H
