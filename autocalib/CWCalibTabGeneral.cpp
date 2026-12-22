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
#include <QWidget>

#include "CWCalibTabGeneral.h"
#include "CValidator.h"
#include "CPreferences.h"

#include "constants.h"
#include "matrix.h"

static const int cStandardEditWidth         = 70;
static const int cSuggestedColumnZeroWidth = 115; // try and keep editor layout

CWCalibTabGeneral::CWCalibTabGeneral(const mediate_calib_t *properties, CWPlotArea *plotArea,QWidget *parent) :
  QFrame(parent)
{
  QVBoxLayout *mainLayout = new QVBoxLayout(this);
  mainLayout->setSpacing(15);

  QGroupBox *calibInputGroup = new QGroupBox("Input",this);
  QGridLayout *calibInputLayout = new QGridLayout(calibInputGroup);
  int row = 0;

  calibInputLayout->setSpacing(3);

  // output
  
  calibInputLayout->addWidget(new QLabel("Output", this), row, 0);
  m_outputFileEdit = new QLineEdit(this);
  m_outputFileEdit->setMaxLength(sizeof(properties->outputFile)-1);
  calibInputLayout->addWidget(m_outputFileEdit, row, 1);
  QPushButton *outputBtn = new QPushButton("Browse", this);
  calibInputLayout->addWidget(outputBtn, row, 2);
  ++row;

  // calibration
  
  calibInputLayout->addWidget(new QLabel("Spectrum to calibrate", this), row, 0);
  m_spectrumFileEdit = new QLineEdit(this);
  m_spectrumFileEdit->setMaxLength(sizeof(properties->spectrumFile)-1);
  calibInputLayout->addWidget(m_spectrumFileEdit, row, 1);
  QPushButton *specBtn = new QPushButton("Browse", this);
  calibInputLayout->addWidget(specBtn, row, 2);
  ++row;

  // solar ref
  
  calibInputLayout->addWidget(new QLabel("Solar Reference", this), row, 0);
  m_refFileEdit = new QLineEdit(this);
  m_refFileEdit->setMaxLength(sizeof(properties->solarRefFile)-1);
  calibInputLayout->addWidget(m_refFileEdit, row, 1);
  QPushButton *refBtn = new QPushButton("Browse", this);
  calibInputLayout->addWidget(refBtn, row, 2);
  ++row;
  
  // FWHM

  calibInputLayout->addWidget(new QLabel("Initial fwhm (nm)", this),row,0);
  m_fwhmEdit = new QLineEdit(this);
  m_fwhmEdit->setFixedWidth(cStandardEditWidth);
  m_fwhmEdit->setValidator(new CDoubleFixedFmtValidator(0.01, 5, 2, m_fwhmEdit));
  calibInputLayout->addWidget(m_fwhmEdit,row,1);
  calibInputLayout->rowStretch(1);
  
  mainLayout->addWidget(calibInputGroup);

  QVBoxLayout *calibOutputLayout = new QVBoxLayout();
  
  m_outputText=new QTextEdit(this);
  m_outputText->setPlainText("");
  m_outputText->setReadOnly(true);
  m_outputText->setFrameStyle(QFrame::StyledPanel); 
  m_outputText->setFixedHeight(60);
  
  calibOutputLayout->addWidget(new QLabel("Output"));
  calibOutputLayout->addWidget(m_outputText);
  
  calibOutputLayout->setSpacing(3);
  mainLayout->addLayout(calibOutputLayout);
  
  m_plotArea=plotArea;
  
  m_plot=new QwtPlot;
  m_plot->setCanvasBackground( Qt::white );
  m_plot->resize( 600, 400 );
  m_plot->setAutoReplot(true);
  
  // Plot curves
  
  m_plot->setTitle( "Calibrated spectrum" );
  // m_plot->setAxisScale( QwtAxis::YLeft, 0.0, 10.0 );
  
  m_grid = new QwtPlotGrid();
  QPen pen(Qt::DotLine);
  pen.setColor(Qt::black);
  m_grid->setPen(pen);
  m_grid->attach( m_plot );    
  
  m_curve = new QwtPlotCurve();
  m_curve->setTitle( "Some Points" );
  m_curve->setStyle(QwtPlotCurve::Lines);     
  m_curve->setPen(QPen(Qt::red, 2.0, Qt::SolidLine));
  m_curve->setRenderHint( QwtPlotItem::RenderAntialiased );  
  
  m_curve->attach( m_plot );
  
  mainLayout->addWidget(m_plot); // should be m_plotArea ?
  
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

  fwhmStr.setNum(properties->fwhm0);
  m_fwhmEdit->validator()->fixup(fwhmStr);
  m_fwhmEdit->setText(fwhmStr);
  
  // Reset files

  m_outputFileEdit->setText(properties->outputFile);
  m_spectrumFileEdit->setText(properties->spectrumFile);
  m_refFileEdit->setText(properties->solarRefFile);
}

void CWCalibTabGeneral::apply(mediate_calib_t *properties) const
{
  properties->fwhm0 = m_fwhmEdit->text().toDouble();
  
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

void CWCalibTabGeneral::output(double *poly,double fwhm,MATRIX_OBJECT *pCalibratedSpectrum)
 {
  // Initialization
   
  char str[4096];
  
  // Display the output
  
  sprintf(str,"poly  %.12e %.12e %.12e %.12e\nfwhm  %.6f\nrange %.4f %.4f\n",
          poly[0], poly[1], poly[2], poly[3],fwhm,pCalibratedSpectrum->matrix[0][0],pCalibratedSpectrum->matrix[0][pCalibratedSpectrum->nl-1]);
      
  m_outputText->setPlainText(str);
  
  m_curve->setSamples(pCalibratedSpectrum->matrix[0],pCalibratedSpectrum->matrix[1],pCalibratedSpectrum->nl);

  m_plot->replot();
  m_plot->show();  
 }

