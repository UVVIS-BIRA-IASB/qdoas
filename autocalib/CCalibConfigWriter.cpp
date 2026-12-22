/*
Qdoas is a cross-platform application for spectral analysis with the DOAS
algorithm.  Copyright (C) 2007  S[&]T and BIRA

*/


#include <QTextStream>

#include "CPathMgr.h"
#include "CCalibConfigWriter.h"
#include "ConfigWriterUtils.h"

#include "constants.h"

#include "debugutil.h"

const char sTrue[] = "true";
const char sFalse[] = "false";

CCalibConfigWriter::CCalibConfigWriter(const mediate_calib_t *properties) :
  m_properties(properties)
{
}

CCalibConfigWriter::~CCalibConfigWriter()
{
}

QString CCalibConfigWriter::write(const QString &fileName)
{
  QString msg;
  FILE *fp = fopen(fileName.toLocal8Bit().constData(), "w");

  if (fp == NULL) {
    QTextStream stream(&msg);

    stream << "Failed to open file '" << fileName << "' for writing.";
    return msg;
  }

  // fp is open for writing ...
  QString tmpStr;
  CPathMgr *pathMgr = CPathMgr::instance();

  fprintf(fp, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<autocalib>\n");

  writePaths(fp);

  const mediate_calib_t *d = m_properties; // convenience

  fprintf(fp, "  <general fwhm=\"%.2f\"", d->fwhm0);

  tmpStr = pathMgr->simplifyPath(QString(d->outputFile));
  fprintf(fp, " output=\"%s\"", tmpStr.toLocal8Bit().data());

  tmpStr = pathMgr->simplifyPath(QString(d->spectrumFile));
  fprintf(fp, " spec=\"%s\"", tmpStr.toLocal8Bit().data());

  tmpStr = pathMgr->simplifyPath(QString(d->solarRefFile));
  fprintf(fp, " ref=\"%s\"", tmpStr.toLocal8Bit().data());

  fprintf(fp, " >\n");

  fprintf(fp, "  </general>\n</autocalib>\n");

  if (fclose(fp)) {
    QTextStream stream(&msg);

    stream << "Error writing to the project file '" << fileName << "'";
  }

  return msg;
}

