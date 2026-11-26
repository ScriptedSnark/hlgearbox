#include "extdll.h"
#include "util.h"
#include "cbase.h"

extern int gmsgButtonHud;

class CControllerHud : public CPointEntity
{
public:
	void Spawn( void );
	void Precache( void );
	void KeyValue( KeyValueData *pkvd );

	int Save( CSave &save );
	int Restore( CRestore &restore );

	void ButtonUse( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );

	BYTE m_rgUnused[4];
	int m_iHoldTime;
};

LINK_ENTITY_TO_CLASS( ps2controller_hud, CControllerHud );

TYPEDESCRIPTION gControllerHudSaveData[] =
{
	DEFINE_FIELD( CControllerHud, m_iHoldTime, FIELD_INTEGER ),
};

IMPLEMENT_SAVERESTORE_TABLE( CControllerHud, CPointEntity, gControllerHudSaveData );

void CControllerHud :: Spawn( void )
{
	Precache();

	pev->solid = SOLID_NOT;
	pev->movetype = MOVETYPE_NONE;
	pev->effects = EF_NODRAW;

	SetUse( &CControllerHud::ButtonUse );
}

void CControllerHud :: Precache( void )
{
	PRECACHE_MODEL( "sprites/controller.spz" );
}

void CControllerHud :: KeyValue( KeyValueData *pkvd )
{
	if ( FStrEq( pkvd->szKeyName, "holdtime" ) )
	{
		m_iHoldTime = atoi( pkvd->szValue );
		pkvd->fHandled = TRUE;
	}
	else
		pkvd->fHandled = FALSE;
}

void CControllerHud :: ButtonUse( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
{
	edict_t *pentPlayer = INDEXENT( 1 );

	if ( !pentPlayer )
		pentPlayer = ENT( 0 );

	CBaseEntity *pPlayer = (CBaseEntity *)GET_PRIVATE( pentPlayer );

	if ( pPlayer )
	{
		MESSAGE_BEGIN( MSG_ONE, gmsgButtonHud, NULL, pPlayer->edict() );
			WRITE_SHORT( pev->spawnflags );
			WRITE_SHORT( m_iHoldTime );
		MESSAGE_END();
	}
}

void RegisterControllerHudMethods()
{
	RegisterMethodPointer( "067", &CControllerHud::ButtonUse );
}
