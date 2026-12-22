/*
Qdoas is a cross-platform application for spectral analysis with the DOAS
algorithm.  Copyright (C) 2007  S[&]T and BIRA

*/


#include <string.h>

#include "mediate_calib.h"
#include "constants.h"

void initializeMediateCalib(mediate_calib_t *d)
{
  // Initializations

  memset(d, 0, sizeof(mediate_calib_t));

  d->fwhm0=0.5;
}
