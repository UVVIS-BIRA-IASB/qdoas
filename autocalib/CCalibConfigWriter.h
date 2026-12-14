/*
Qdoas is a cross-platform application for spectral analysis with the DOAS
algorithm.  Copyright (C) 2007  S[&]T and BIRA

*/


#ifndef _CRINGCONFIGWRITER_H_GUARD
#define _CRINGCONFIGWRITER_H_GUARD

#include <cstdio>

#include "mediate_calib.h"

class CCalibConfigWriter
{
 public:
  CCalibConfigWriter(const mediate_calib_t *properties);
  ~CCalibConfigWriter();

  QString write(const QString &fileName);

 private:
  const mediate_calib_t *m_properties;
};

#endif
