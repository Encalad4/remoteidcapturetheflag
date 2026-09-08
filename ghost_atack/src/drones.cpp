/*
 * =============================================================================
 *  drones.cpp - Dados estaticos dos 5 UAV simulados
 * =============================================================================
 */
#include "drones.h"

FakeDrone drones[NUM_DRONES] = {
    // UAS_ID              OP_ID          dLat     dLon     dAlt  hdg  v    tipo                                        MAC                              phase
    {"ANSI1234560000001", "CS538-001",  0.00010,  0.00010,  50,  45,  8.0, ODID_UATYPE_HELICOPTER_OR_MULTIROTOR, {0x02,0x11,0x22,0x33,0x44,0x01}, 0.0f},
    {"ANSI1234560000002", "CS538-002", -0.00015,  0.00020,  70, 120,  6.0, ODID_UATYPE_HELICOPTER_OR_MULTIROTOR, {0x02,0x11,0x22,0x33,0x44,0x02}, 0.0f},
    {"ANSI1234560000003", "CS538-003",  0.00020, -0.00015,  90, 200, 10.0, ODID_UATYPE_AEROPLANE,                {0x02,0x11,0x22,0x33,0x44,0x03}, 0.0f},
    {"ANSI1234560000004", "CS538-004", -0.00020, -0.00010,  40, 290,  5.0, ODID_UATYPE_HELICOPTER_OR_MULTIROTOR, {0x02,0x11,0x22,0x33,0x44,0x04}, 0.0f},
    {"ANSI1234560000005", "CS538-005",  0.00005,  0.00025, 120, 350, 12.0, ODID_UATYPE_AEROPLANE,                {0x02,0x11,0x22,0x33,0x44,0x05}, 0.0f},
};
