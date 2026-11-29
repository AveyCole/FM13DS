/* 3DS HAL: flash JEDEC ids. The SD image pretends to be the UC25HQ80. */
#pragma once
#include <stdint.h>
#define FL_JEDEC_PUYA 0x856014u
#define FL_JEDEC_UC25 0xB36014u
#define FL_JEDEC_OK(id) ((id) == FL_JEDEC_PUYA || (id) == FL_JEDEC_UC25)
