#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "monsters.h"
#include "scripted.h"

LINK_ENTITY_TO_CLASS( info_aievent, CAIEvent );

void CAIEvent :: Spawn( void )
{
	pev->classname = MAKE_STRING( "info_aievent" );
}

void CAIEvent :: KeyValue( KeyValueData *pkvd )
{
	if ( FStrEq( pkvd->szKeyName, "eventtype" ) )
	{
		m_iEventType = atoi( pkvd->szValue );
		pkvd->fHandled = TRUE;
	}
	else if ( FStrEq( pkvd->szKeyName, "anglerange" ) )
	{
		m_flAngleRange = atof( pkvd->szValue );
		pkvd->fHandled = TRUE;
	}
	else if ( FStrEq( pkvd->szKeyName, "animcount" ) )
	{
		m_iAnimCount = atoi( pkvd->szValue );
		pkvd->fHandled = TRUE;
	}
	else if ( FStrEq( pkvd->szKeyName, "probability" ) )
	{
		m_iProbability = atoi( pkvd->szValue );
		pkvd->fHandled = TRUE;
	}
	else if ( FStrEq( pkvd->szKeyName, "usetarget" ) )
	{
		m_iszUseTarget = ALLOC_STRING( pkvd->szValue );
		pkvd->fHandled = TRUE;
	}
	else
		CCineAI::KeyValue( pkvd );
}

void CAIEvent :: SequenceDone( CBaseMonster *pMonster )
{
	if ( m_iEventType == 2 )
	{
		m_iAnimsPlayed++;

		if ( m_iAnimsPlayed < m_iAnimCount )
			return;
	}

	CCineAI::SequenceDone( pMonster );
}
