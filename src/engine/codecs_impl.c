/* Single C translation unit for the audio decoders (both are C libraries). */
#define _CRT_SECURE_NO_WARNINGS
#include <limits.h>
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "stb_vorbis.c"

#define JAR_XM_IMPLEMENTATION
#include "jar_xm.h"
