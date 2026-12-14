/*
Qdoas is a cross-platform application for spectral analysis with the DOAS
algorithm.  Copyright (C) 2007  S[&]T and BIRA

*/


#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QLabel>
#include <QPushButton>
#include <QFileDialog>

#include "CWCalibTabGeneral.h"
#include "CValidator.h"
#include "CPreferences.h"

#include "constants.h"

static const int cStandardEditWidth         = 70;
static const int cSuggestedColumnZeroWidth = 115; // try and keep editor layout

CWCalibTabGeneral::CWCalibTabGeneral(const mediate_calib_t *properties, QWidget *parent) :
  QFrame(parent)
{
  QVBoxLayout *mainLayout = new QVBoxLayout(this);
  mainLayout->setSpacing(15);

  QGridLayout *calibLayout = new QGridLayout;
  int row = 0;

  calibLayout->setSpacing(3);

  // output
  
  calibLayout->addWidget(new QLabel("Output", this), row, 0);
  m_outputFileEdit = new QLineEdit(this);
  m_outputFileEdit->setMaxLength(sizeof(properties->outputFile)-1);
  calibLayout->addWidget(m_outputFileEdit, row, 1);
  QPushButton *outputBtn = new QPushButton("Browse", this);
  calibLayout->addWidget(outputBtn, row, 2);
  ++row;

  // calibration
  
  calibLayout->addWidget(new QLabel("Spectrum to calibrate", this), row, 0);
  m_spectrumFileEdit = new QLineEdit(this);
  m_spectrumFileEdit->setMaxLength(sizeof(properties->spectrumFile)-1);
  calibLayout->addWidget(m_spectrumFileEdit, row, 1);
  QPushButton *specBtn = new QPushButton("Browse", this);
  calibLayout->addWidget(specBtn, row, 2);
  ++row;

  // solar ref
  
  calibLayout->addWidget(new QLabel("Solar Reference", this), row, 0);
  m_refFileEdit = new QLineEdit(this);
  m_refFileEdit->setMaxLength(sizeof(properties->solarRefFile)-1);
  calibLayout->addWidget(m_refFileEdit, row, 1);
  QPushButton *refBtn = new QPushButton("Browse", this);
  calibLayout->addWidget(refBtn, row, 2);
  ++row;
  
  // FWHM

  calibLayout->addWidget(new QLabel("Initial fwhm (nm)", this),row,0);
  m_fwhmEdit = new QLineEdit(this);
  m_fwhmEdit->setFixedWidth(cStandardEditWidth);
  m_fwhmEdit->setValidator(new CDoubleFixedFmtValidator(0.01, 5, 2, m_fwhmEdit));
  calibLayout->addWidget(m_fwhmEdit,row,1);
  calibLayout->rowStretch(1);

  mainLayout->addLayout(calibLayout);
  mainLayout->addStretch(1);

  // initialize
  reset(properties);

  // connections
  connect(outputBtn, SIGNAL(clicked()), this, SLOT(slotBrowseOutput()));
  connect(specBtn, SIGNAL(clicked()), this, SLOT(slotBrowseSpectrum()));
  connect(refBtn, SIGNAL(clicked()), this, SLOT(slotBrowseSolarReference()));

}

CWCalibTabGeneral::~CWCalibTabGeneral()
{
}

void CWCalibTabGeneral::reset(const mediate_calib_t *properties)
{
  // temp
  
  QString fwhmStr;

  fwhmStr.setNum(properties->fwhm);
  m_fwhmEdit->validator()->fixup(fwhmStr);
  m_fwhmEdit->setText(fwhmStr);
  
  // Reset files

  m_outputFileEdit->setText(properties->outputFile);
  m_spectrumFileEdit->setText(properties->spectrumFile);
  m_refFileEdit->setText(properties->solarRefFile);
}

void CWCalibTabGeneral::apply(mediate_calib_t *properties) const
{
  properties->fwhm = m_fwhmEdit->text().toDouble();
  
  strcpy(properties->outputFile, m_outputFileEdit->text().toLocal8Bit().constData());
  strcpy(properties->spectrumFile, m_spectrumFileEdit->text().toLocal8Bit().constData());
  strcpy(properties->solarRefFile, m_refFileEdit->text().toLocal8Bit().constData());
}

void CWCalibTabGeneral::slotBrowseOutput()
{
  CPreferences *pref = CPreferences::instance();

  QString filename = QFileDialog::getSaveFileName(this, "Output File",
                          pref->directoryName("Output"),
                          "All files (*)");


  if (!filename.isEmpty()) {
    pref->setDirectoryNameGivenFile("Output", filename);

    m_outputFileEdit->setText(filename);
  }
}

void CWCalibTabGeneral::slotBrowseSpectrum()
{
  CPreferences *pref = CPreferences::instance();

  QString filename = QFileDialog::getOpenFileName(this, "Input file with a spectrum to calibrate",
                          pref->directoryName("Autocalib_spec"),
                          "Spectrum File (*.asc);;All files (*)");
  if (!filename.isEmpty()) {
    pref->setDirectoryNameGivenFile("Autocalib_spec", filename);

    m_spectrumFileEdit->setText(filename);
  }
}

void CWCalibTabGeneral::slotBrowseSolarReference()
{
  CPreferences *pref = CPreferences::instance();

  QString filename = QFileDialog::getOpenFileName(this, "High resolution solar spectrum File",
                          pref->directoryName("Autocalib_ref"),
                          "Kurucz File (*.ktz);;All files (*)");

  if (!filename.isEmpty()) {
    pref->setDirectoryNameGivenFile("Autocalib_ref", filename);

    m_refFileEdit->setText(filename);
  }
}

