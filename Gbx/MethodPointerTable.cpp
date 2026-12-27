#include "Kernel.h"
#include "MethodPointerTable.h"
#include <strings.h>

#define METHOD_BUCKETS 100
#define METHOD_ENTRIES_PER_BLOCK 50
#define ENTITY_FACTORY_ENTRIES 293

struct MethodPointerEntry
{
	unsigned int hash;
	const char* name;

	union
	{
		uint64_t method;
		ENTITYINIT factory;
	};

	MethodPointerEntry* next;
};

struct MethodPointerBucket
{
	int count;
	MethodPointerEntry* first;
};

class CMethodPointerTable
{
public:
	CMethodPointerTable( void );
	virtual ~CMethodPointerTable( void ) {}
	virtual MethodPointerEntry* NewEntry( void ) { return new MethodPointerEntry; }
	virtual unsigned int BucketIndex( unsigned int hash ) { return hash % m_iBucketCount; }

	MethodPointerEntry* Register( const char* name );
	const char* NameForMethod( uint64_t method );
	MethodPointerEntry* EntryFromName( const char* name );
	void Report( const char* name );

private:
	unsigned int Hash( const char* name );
	float LoadFactor( void );
	MethodPointerEntry* Find( MethodPointerBucket& bucket, const char* name );
	MethodPointerBucket m_Buckets[METHOD_BUCKETS];
	int m_iBucketCount;
	int m_iCount;
};

class CMethodPointerRegistry : public CMethodPointerTable
{
public:
	CMethodPointerRegistry( void ) : m_pEntries(NULL), m_iNextEntry(0), m_iEntryCapacity(0) {}
	MethodPointerEntry* NewEntry( void );

private:
	MethodPointerEntry* m_pEntries;
	int m_iNextEntry;
	int m_iEntryCapacity;
};

class CEntityFactoryTable : public CMethodPointerTable
{
public:
	CEntityFactoryTable( void ) { m_iNextEntry = 0; }
	MethodPointerEntry* NewEntry( void ) { return &m_Entries[m_iNextEntry++]; }

private:
	MethodPointerEntry m_Entries[ENTITY_FACTORY_ENTRIES];
	int m_iNextEntry;
};

CMethodPointerRegistry gMethodPointerTable;

CEntityFactoryTable gEntityFactoryTable __attribute__((init_priority(101)));

/*
========================
CMethodPointerTable::CMethodPointerTable
========================
*/
CMethodPointerTable::CMethodPointerTable( void )
{
	m_iBucketCount = METHOD_BUCKETS;
	m_iCount = 0;
}

/*
========================
CMethodPointerRegistry::NewEntry
========================
*/
MethodPointerEntry* CMethodPointerRegistry::NewEntry( void )
{
	if (m_iNextEntry == m_iEntryCapacity)
	{
		m_pEntries = new MethodPointerEntry[METHOD_ENTRIES_PER_BLOCK];
		m_iEntryCapacity = METHOD_ENTRIES_PER_BLOCK;
		m_iNextEntry = 0;
	}

	return &m_pEntries[m_iNextEntry++];
}

/*
========================
CMethodPointerTable::Hash
========================
*/
unsigned int CMethodPointerTable::Hash( const char* name )
{
	unsigned int hash = 0;

	while (*name)
		hash += (unsigned char)*name++;

	return hash;
}

/*
========================
CMethodPointerTable::LoadFactor
========================
*/
float CMethodPointerTable::LoadFactor( void )
{
	return (float)m_iCount / m_iBucketCount;
}

/*
========================
CMethodPointerTable::Find
========================
*/
MethodPointerEntry* CMethodPointerTable::Find( MethodPointerBucket& bucket, const char* name )
{
	MethodPointerEntry* entry = bucket.first;

	for (; entry && strcasecmp(entry->name, name); entry = entry->next)
		;

	return entry;
}

/*
========================
CMethodPointerTable::Register
========================
*/
MethodPointerEntry* CMethodPointerTable::Register( const char* name )
{
	unsigned int hash = Hash(name);

	MethodPointerBucket &bucket = m_Buckets[BucketIndex(hash)];
	MethodPointerEntry* entry = Find(bucket, name);

	if (entry)
		return entry;

	entry = NewEntry();
	entry->name = name;
	entry->hash = hash;
	entry->next = bucket.first;
	bucket.first = entry;
	bucket.count++;
	m_iCount++;
	return entry;
}

/*
========================
CMethodPointerTable::NameForMethod
========================
*/
const char* CMethodPointerTable::NameForMethod( uint64_t method )
{
	for (int i = 0; i < m_iBucketCount; i++)
	{
		for (MethodPointerEntry* entry = m_Buckets[i].first; entry; entry = entry->next)
		{
			if (entry->method == method)
				return entry->name;
		}
	}

	return NULL;
}

/*
========================
CMethodPointerTable::EntryFromName
========================
*/
MethodPointerEntry* CMethodPointerTable::EntryFromName( const char* name )
{
	return Find(m_Buckets[BucketIndex(Hash(name))], name);
}

/*
========================
CMethodPointerTable::Report
========================
*/
void CMethodPointerTable::Report( const char* name )
{
	void* file = FS_Open(name, "w");

	FS_FPrintf(file, "Num Elements: [%5d]\r\n", m_iCount);
	FS_FPrintf(file, "Num Slots   : [%5d]\r\n", m_iBucketCount);
	FS_FPrintf(file, "Load Factor : [%f]\r\n", LoadFactor());
	FS_FPrintf(file, "\r\n");

	for (int i = 0; i < m_iBucketCount; i++)
		FS_FPrintf(file, "Slot [%5d] -> [%5d] elements\r\n", i, m_Buckets[i].count);

	FS_Close(file);
}

/*
=====================
RegisterMethodPointer
=====================
*/
void RegisterMethodPointer( const char* name, uint64_t method )
{
	gMethodPointerTable.Register(name)->method = method;
}

/*
====================
NameForMethodPointer
====================
*/
const char* NameForMethodPointer( uint64_t method )
{
	return gMethodPointerTable.NameForMethod(method);
}

/*
=====================
MethodPointerFromName
=====================
*/
uint64_t MethodPointerFromName( const char* name )
{
	MethodPointerEntry* entry = gMethodPointerTable.EntryFromName(name);

	return entry ? entry->method : 0;
}

/*
========================
CEntityFactoryLink::CEntityFactoryLink
========================
*/
CEntityFactoryLink::CEntityFactoryLink( const char* name, ENTITYINIT factory )
{
	gEntityFactoryTable.Register(name)->factory = factory;
}

/*
=============
GetEntityInit
=============
*/
ENTITYINIT GetEntityInit( const char* name )
{
	MethodPointerEntry* entry = gEntityFactoryTable.EntryFromName(name);

	return entry ? entry->factory : NULL;
}
