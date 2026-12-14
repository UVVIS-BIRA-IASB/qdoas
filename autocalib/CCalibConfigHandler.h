/*
Qdoas is a cross-platform application for spectral analysis with the DOAS
algorithm.  Copyright (C) 2007  S[&]T and BIRA

*/


#ifndef _CCALIBCONFIGHANDLER_H_GUARD
#define _CCALIBCONFIGHANDLER_H_GUARD

#include "CConfigHandler.h"

#include "mediate_calib.h"

//------------------------------------------------------------------

class CCalibConfigHandler : public CConfigHandler
{
 public:
  CCalibConfigHandler();

  const mediate_calib_t* properties(void) const;

protected:
  virtual void start_subhandler(const xmlstring& name,
                                const std::map<xmlstring, std::string>& attributes) override;

 private:
  mediate_calib_t m_properties;
};

inline const mediate_calib_t* CCalibConfigHandler::properties(void) const { return &m_properties; }

//------------------------------------------------------------------

class CCalibGeneralSubHandler : public CConfigSubHandler
{
 public:
  CCalibGeneralSubHandler(CConfigHandler *master, mediate_calib_t *d);

  virtual void start(const std::map<xmlstring, std::string>& attributes) override;
  virtual void start(const xmlstring& element, const std::map<xmlstring, std::string>& attributes) override;

 private:
  mediate_calib_t *m_d;
};

#endif
