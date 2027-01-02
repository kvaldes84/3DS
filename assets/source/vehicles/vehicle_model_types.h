#ifndef ARCADRACER_VEHICLE_MODEL_TYPES_H
#define ARCADRACER_VEHICLE_MODEL_TYPES_H
#include <stdint.h>
typedef struct { float pos[3]; float normal[3]; uint8_t rgba[4]; } NsxVertex;
typedef struct { uint16_t first, count; float pivot[3]; } NsxPart;
enum { NSX_BODY, NSX_TAILLAMP, NSX_POD_L, NSX_LENS_L, NSX_POD_R, NSX_LENS_R, NSX_WHEEL_FL, NSX_WHEEL_FR, NSX_WHEEL_RL, NSX_WHEEL_RR, NSX_PART_COUNT };
#endif
