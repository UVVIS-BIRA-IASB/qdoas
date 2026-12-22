/*
Qdoas is a cross-platform application for spectral analysis with the DOAS
algorithm.  Copyright (C) 2007  S[&]T and BIRA

*/


#ifndef _MEDIATE_CALIB_H_GUARD
#define _MEDIATE_CALIB_H_GUARD

#include "mediate_limits.h"
#include "mediate_general.h"

#if defined(_cplusplus) || defined(__cplusplus)
extern "C" {
#endif

  /* Calib */

  typedef struct mediate_calib
  {
    double fwhm0;
    char outputFile[FILENAME_BUFFER_LENGTH];
    char spectrumFile[FILENAME_BUFFER_LENGTH];
    char solarRefFile[FILENAME_BUFFER_LENGTH];
    
  } mediate_calib_t;
  
  void initializeMediateCalib(mediate_calib_t *d);

#if defined(_cplusplus) || defined(__cplusplus)
}
#endif

#endif
