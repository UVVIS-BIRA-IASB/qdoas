/*
Qdoas is a cross-platform application for spectral analysis with the DOAS
algorithm.  Copyright (C) 2007  S[&]T and BIRA

*/

#include <cstring>

#include "CCalibConfigHandler.h"
#include "CPathSubHandler.h"
#include "CConfigSubHandlerUtils.h"

#include "constants.h"

#include "debugutil.h"

using std::map;
using std::string;

CCalibConfigHandler::CCalibConfigHandler() :
  CConfigHandler()
{
  initializeMediateCalib(&m_properties);
}

void CCalibConfigHandler::start_subhandler(const xmlstring& name,
                                          const map<xmlstring, string>& atts)
{
  if (name == "general") {
    // new General handler
    install_subhandler(new CCalibGeneralSubHandler(this, &m_properties), atts);
  }
  else if (name == "paths") {
    // new Path handler
    install_subhandler(new CPathSubHandler(this), atts);
  }
}

//------------------------------------------------------------------------
//
// Handler for <general> element (and sub elements)

CCalibGeneralSubHandler::CCalibGeneralSubHandler(CConfigHandler *master, mediate_calib_t *d) :
  CConfigSubHandler(master),
  m_d(d)
{
}

void CCalibGeneralSubHandler::start(const map<xmlstring, string> &atts)
{
  string str;

  m_d->fwhm0 = stod(value(atts, "fwhm"));

  str = value(atts, "output");
  if (!str.empty()) {
    str = m_master->pathExpand(str);
    if (str.length() < (int)sizeof(m_d->outputFile))
      strcpy(m_d->outputFile, str.c_str());
    else
      throw std::runtime_error("Output Filename too long");
  }
  str = value(atts, "spec");
  if (!str.empty()) {
    str = m_master->pathExpand(str);
    if (str.length() < (int)sizeof(m_d->spectrumFile))
      strcpy(m_d->spectrumFile, str.c_str());
    else
      throw std::runtime_error("Solar Reference Filename too long");
  }  
  str = value(atts, "ref");
  if (!str.empty()) {
    str = m_master->pathExpand(str);
    if (str.length() < (int)sizeof(m_d->solarRefFile))
      strcpy(m_d->solarRefFile, str.c_str());
    else
      throw std::runtime_error("Solar Reference Filename too long");
  }
}

void CCalibGeneralSubHandler::start(const xmlstring &element, const map<xmlstring, string> &atts)
{
}
