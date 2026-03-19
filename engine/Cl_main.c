#include "client.h"

client_state_t cl[MAX_LOCAL_CLIENTS];
client_static_t cls[MAX_LOCAL_CLIENTS];
unsigned char *cl_entities[MAX_LOCAL_CLIENTS];
int cl_update_backup[MAX_LOCAL_CLIENTS] = { 8, 8 };
int cl_update_mask[MAX_LOCAL_CLIENTS] = { 7, 7 };
lightstyle_t cl_lightstyle[MAX_LIGHTSTYLES];
