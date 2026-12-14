/*
Qdoas is a cross-platform application for spectral analysis with the DOAS
algorithm.  Copyright (C) 2007  S[&]T and BIRA

*/


#ifndef _CWRINGTABGENERAL_H_GUARD
#define _CWRINGTABGENERAL_H_GUARD

#include <QFrame>
#include <QLineEdit>
#include <QComboBox>
#include <QCheckBox>

#include "mediate_calib.h"

class CWCalibTabGeneral : public QFrame
{
Q_OBJECT
 public:
  CWCalibTabGeneral(const mediate_calib_t *properties, QWidget *parent = 0);
  virtual ~CWCalibTabGeneral();

  void reset(const mediate_calib_t *properties);
  void apply(mediate_calib_t *properties) const;

  public slots:
    void slotBrowseOutput(void);
    void slotBrowseSpectrum(void);
    void slotBrowseSolarReference(void);

 private:
  QLineEdit * m_fwhmEdit;
  QLineEdit *m_outputFileEdit, *m_spectrumFileEdit, *m_refFileEdit;
};

#endif
