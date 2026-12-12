//=============================================================================//
//
// Purpose: Behavior-free client recv-table registrations for filter/trigger/
// point entities.
//
// LOCAL (retail parity): retail client registers DT_BaseFilter,
// DT_Filter*, DT_BaseTrigger, DT_Trigger* and DT_PointEntity recv tables
// (its decoder creation requires them). The enhanced fork housed the client
// versions of these classes in the trigger-prediction directory; with
// prediction removed, only their recv tables + entity linkage are needed
// here for send/recv matching. No Spawn/Touch/prediction behavior lives in
// this file by design.
//=============================================================================
#include "cbase.h"
#include "c_baseentity.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#define MAX_FILTERS 5

class C_BaseFilter : public C_BaseEntity
{
	DECLARE_CLASS( C_BaseFilter, C_BaseEntity );
public:
	DECLARE_CLIENTCLASS();
	bool m_bNegated;
};
IMPLEMENT_CLIENTCLASS_DT( C_BaseFilter, DT_BaseFilter, CBaseFilter )
	RecvPropBool( RECVINFO( m_bNegated ) )
END_RECV_TABLE()
LINK_ENTITY_TO_CLASS( filter_base, C_BaseFilter );

class C_FilterMultiple : public C_BaseFilter
{
	DECLARE_CLASS( C_FilterMultiple, C_BaseFilter );
public:
	DECLARE_CLIENTCLASS();
	string_t m_iFilterName[MAX_FILTERS];
	int m_nFilterType;
};
IMPLEMENT_CLIENTCLASS_DT( C_FilterMultiple, DT_FilterMultiple, CFilterMultiple )
	RecvPropArray( RecvPropString( RECVINFO( m_iFilterName[0] ), 0, RecvProxy_StringToStringT ), m_iFilterName ),
	RecvPropInt( RECVINFO( m_nFilterType ) )
END_RECV_TABLE()
LINK_ENTITY_TO_CLASS( filter_multi, C_FilterMultiple );

class C_FilterName : public C_BaseFilter
{
	DECLARE_CLASS( C_FilterName, C_BaseFilter );
public:
	DECLARE_CLIENTCLASS();
	string_t m_iFilterName;
};
IMPLEMENT_CLIENTCLASS_DT( C_FilterName, DT_FilterName, CFilterName )
	RecvPropString( RECVINFO( m_iFilterName ), 0, RecvProxy_StringToStringT )
END_RECV_TABLE()
LINK_ENTITY_TO_CLASS( filter_activator_name, C_FilterName );

class C_FilterClass : public C_BaseFilter
{
	DECLARE_CLASS( C_FilterClass, C_BaseFilter );
public:
	DECLARE_CLIENTCLASS();
	string_t m_iFilterClass;
};
IMPLEMENT_CLIENTCLASS_DT( C_FilterClass, DT_FilterClass, CFilterClass )
	RecvPropString( RECVINFO( m_iFilterClass ), 0, RecvProxy_StringToStringT )
END_RECV_TABLE()
LINK_ENTITY_TO_CLASS( filter_activator_class, C_FilterClass );

class C_FilterTeam : public C_BaseFilter
{
	DECLARE_CLASS( C_FilterTeam, C_BaseFilter );
public:
	DECLARE_CLIENTCLASS();
	int m_iFilterTeam;
};
IMPLEMENT_CLIENTCLASS_DT( C_FilterTeam, DT_FIlterTeam, CFilterTeam )
	RecvPropInt( RECVINFO( m_iFilterTeam ) )
END_RECV_TABLE()
LINK_ENTITY_TO_CLASS( filter_activator_team, C_FilterTeam );

class C_FilterMassGreater : public C_BaseFilter
{
	DECLARE_CLASS( C_FilterMassGreater, C_BaseFilter );
public:
	DECLARE_CLIENTCLASS();
	float m_fFilterMass;
};
IMPLEMENT_CLIENTCLASS_DT( C_FilterMassGreater, DT_FilterMassGreater, CFilterMassGreater )
	RecvPropFloat( RECVINFO( m_fFilterMass ) )
END_RECV_TABLE()
LINK_ENTITY_TO_CLASS( filter_activator_mass_greater, C_FilterMassGreater );

class C_BaseTrigger : public C_BaseEntity
{
	DECLARE_CLASS( C_BaseTrigger, C_BaseEntity );
public:
	DECLARE_CLIENTCLASS();
	int m_bDisabled;
	string_t m_target;
	string_t m_iFilterName;
};
IMPLEMENT_CLIENTCLASS_DT( C_BaseTrigger, DT_BaseTrigger, CBaseTrigger )
	RecvPropInt( RECVINFO( m_bDisabled ) ),
	RecvPropString( RECVINFO( m_target ), 0, RecvProxy_StringToStringT ),
	RecvPropString( RECVINFO( m_iFilterName ), 0, RecvProxy_StringToStringT )
END_RECV_TABLE()
LINK_ENTITY_TO_CLASS( trigger, C_BaseTrigger );

class C_TriggerMultiple : public C_BaseTrigger
{
	DECLARE_CLASS( C_TriggerMultiple, C_BaseTrigger );
public:
	DECLARE_CLIENTCLASS();
};
IMPLEMENT_CLIENTCLASS_DT( C_TriggerMultiple, DT_TriggerMultiple, CTriggerMultiple )
END_RECV_TABLE()
LINK_ENTITY_TO_CLASS( trigger_multiple, C_TriggerMultiple );

class C_TriggerPush : public C_BaseTrigger
{
	DECLARE_CLASS( C_TriggerPush, C_BaseTrigger );
public:
	DECLARE_CLIENTCLASS();
	Vector m_vecPushDir;
	float m_flAlternateTicksFix;
	float m_flPushSpeed;
};
IMPLEMENT_CLIENTCLASS_DT( C_TriggerPush, DT_TriggerPush, CTriggerPush )
	RecvPropVector( RECVINFO( m_vecPushDir ) ),
	RecvPropFloat( RECVINFO( m_flAlternateTicksFix ) ),
	RecvPropFloat( RECVINFO( m_flPushSpeed ) )
END_RECV_TABLE()
LINK_ENTITY_TO_CLASS( trigger_push, C_TriggerPush );

class C_TriggerTeleport : public C_BaseTrigger
{
	DECLARE_CLASS( C_TriggerTeleport, C_BaseTrigger );
public:
	DECLARE_CLIENTCLASS();
	string_t m_iLandmark;
};
IMPLEMENT_CLIENTCLASS_DT( C_TriggerTeleport, DT_TriggerTeleport, CTriggerTeleport )
	RecvPropString( RECVINFO( m_iLandmark ), 0, RecvProxy_StringToStringT )
END_RECV_TABLE()
LINK_ENTITY_TO_CLASS( trigger_teleport, C_TriggerTeleport );

class C_TriggerGravity : public C_BaseTrigger
{
	DECLARE_CLASS( C_TriggerGravity, C_BaseTrigger );
public:
	DECLARE_CLIENTCLASS();
	float m_flGravity;
};
IMPLEMENT_CLIENTCLASS_DT( C_TriggerGravity, DT_TriggerGravity, CTriggerGravity )
	RecvPropFloat( RECVINFO( m_flGravity ) )
END_RECV_TABLE()
LINK_ENTITY_TO_CLASS( trigger_gravity, C_TriggerGravity );

class C_PointEntity : public C_BaseEntity
{
	DECLARE_CLASS( C_PointEntity, C_BaseEntity );
public:
	DECLARE_CLIENTCLASS();
};
IMPLEMENT_CLIENTCLASS_DT( C_PointEntity, DT_PointEntity, CPointEntity )
END_RECV_TABLE()
LINK_ENTITY_TO_CLASS( info_teleport_destination, C_PointEntity );
