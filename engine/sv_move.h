// sv_move.h
#ifndef SV_MOVE_H
#define SV_MOVE_H

qboolean SV_CheckBottom( edict_t* ent );
qboolean SV_movetest( edict_t* ent, const float* move, qboolean relink );
qboolean SV_movestep( edict_t* ent, const float* move, qboolean relink );
void SV_MoveToOrigin_I( edict_t* ent, const float* pflGoal, float dist, int iStrafe );

#endif // SV_MOVE_H
