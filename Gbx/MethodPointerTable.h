#ifndef METHOD_POINTER_TABLE_H
#define METHOD_POINTER_TABLE_H

#include <stdint.h>
#include <string.h>

struct entvars_s;
typedef void (*ENTITYINIT)( struct entvars_s *pev );

#ifdef __cplusplus
extern "C" {
#endif
ENTITYINIT GetEntityInit( const char *name );
#ifdef __cplusplus
}

class CEntityFactoryLink
{
public:
	CEntityFactoryLink( const char *name, ENTITYINIT factory );
};

void RegisterMethodPointer(const char *name, uint64_t method);
const char *NameForMethodPointer(uint64_t method);
uint64_t MethodPointerFromName(const char *name);

template <class C, class T>
void RegisterMethodPointer( const char *name, T C::*method )
{
	uint64_t value;

	memcpy( &value, &method, sizeof(value) );
	RegisterMethodPointer( name, value );
}
#endif

#endif // METHOD_POINTER_TABLE_H
