/*
Qdoas is a cross-platform application for spectral analysis with the DOAS
algorithm.  Copyright (C) 2007  S[&]T and BIRA

*/


#ifndef _CRINGENGINECONTROLLER_H_GUARD
#define _CRINGENGINECONTROLLER_H_GUARD

#include <QObject>

#include "CEngineController.h"

class CCalibEngineController : public QObject, public CEngineController
{
Q_OBJECT
 public:
  CCalibEngineController(QObject *parent);
  virtual ~CCalibEngineController();

  // only need to worry about plot data and erro messages

  virtual void notifyPlotData(std::map<int, CPlotPageData> pageMap) override;
  virtual void notifyErrorMessages(int highestErrorLevel, const std::vector<CEngineError> &errorMessages) override;

 signals:
  void signalPlotPage(std::shared_ptr<const CPlotPageData> page);
  void signalErrorMessages(int highestErrorLevel, const QString &message);
};

#endif
