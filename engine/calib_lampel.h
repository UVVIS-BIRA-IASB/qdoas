/*
 * calib_lampel.h
 *
 * Wavelength calibration and spectral resolution estimate of a measured solar
 * spectrum by correlating solar-line "extrema patterns" with a Kurucz atlas.
 *
 * Algorithm : Johannes Lampel (PhD thesis, Univ. Heidelberg, 2014).
 * MATLAB    : calibrate_spectrum.m / calibrate.m / extrprop_ext.m / convtest.m
 *             (QDOAS/calib).
 * C port    : 2026-11, straight translation of the MATLAB code; see README.md
 *             for the list of deviations (all optional / edge-case only).
 *
 * Conventions
 *   - Pixel coordinate is 1-based, as in MATLAB: lambda(px) = polyval(poly, px)
 *     with px = 1 .. n.
 *   - Polynomial coefficients are in MATLAB polyval order (highest degree
 *     first): lambda = p[0]*px^3 + p[1]*px^2 + p[2]*px + p[3].
 *   - Wavelengths in nm, sigma = FWHM / 2.3548 (Gaussian).
 *   - The Kurucz grid must be regular-ish and have > 6001 points (the MATLAB
 *     code builds the Gaussian kernel around Kurucz point 6000, ~800 nm for
 *     the 0.1 nm kurucz_conv10 grid).
 */
#ifndef CALIB_LAMPEL_H
#define CALIB_LAMPEL_H

#ifdef __cplusplus
extern "C" {
#endif

/* return codes */
#define CALIB_OK              0
#define CALIB_ERR_ALLOC       1   /* memory allocation */
#define CALIB_ERR_INPUT       2   /* bad arguments (sizes, sigma, ...) */
#define CALIB_ERR_NO_EXTREMA  3   /* no usable extrema in sun or Kurucz */
#define CALIB_ERR_FIT         4   /* not enough points for a polynomial fit */
#define CALIB_ERR_FEW_VALID   5   /* < 6 valid points at the end (MATLAB "return") */
#define CALIB_ERR_ITER        6   /* outlier loop did not converge (safety) */

typedef struct {
  /* 1 (default) = reproduce MATLAB exactly, including two suspected bugs of
   * convtest.m:
   *   (a) the sun pixel range is searched on px = 1..2042 (hard-coded)
   *       instead of 1..n;
   *   (b) extrprop_ext is called on kurucz(ikl:ikh) together with the
   *       derivative of the FULL Kurucz spectrum (indices 1..ikh-ikl+1, i.e.
   *       ~200 nm onwards) instead of the matching sub-range.
   * 0 = corrected version (n instead of 2042, matching derivative range).    */
  int matlab_compat;

  /* MATLAB constants, exposed for tests (defaults in calib_lampel_default_options) */
  int    kurucz_center_index;   /* im = 6000 (1-based) */
  int    max_2nd_choices;       /* max2ndchoices = 10 */
  double weight_eps;            /* weps = 0.01 */
  double weight_exp;            /* wexp = 1 */
  int    verbose;               /* 0 silent, 1 summary on stderr */
} calib_lampel_options;

void calib_lampel_default_options(calib_lampel_options *opt);

/*
 * Equivalent of calibrate.m
 *   sun[n]            measured spectrum
 *   sigmadef          starting Gaussian sigma (nm)
 *   lowwl, highwl     Kurucz range used (nm)
 *   kwl[nk], ki[nk]   Kurucz wavelength / intensity
 * Output
 *   polycal[4]        cubic calibration polynomial (highest degree first)
 *   psigma            estimated sigma (nm)
 * On CALIB_ERR_FEW_VALID polycal = {0,0,0,0} and psigma = sigmadef, as in
 * MATLAB.
 */
int calib_lampel_calibrate(const double *sun, int n, double sigmadef,
                           double lowwl, double highwl,
                           const double *kwl, const double *ki, int nk,
                           const calib_lampel_options *opt,
                           double polycal[4], double *psigma);

/*
 * Equivalent of calibrate_spectrum.m (two-step calibration)
 *   sun[n]     measured spectrum (whole detector, nominally 220-800 nm)
 *   fwhm0      first guess of FWHM (nm)
 * Output
 *   lambda[n]  wavelength of each pixel (may be NULL)
 *   fwhm       retrieved FWHM (nm)
 *   poly[4]    final calibration polynomial (may be NULL)
 */
int calib_lampel_spectrum(const double *sun, int n, double fwhm0,
                          const double *kwl, const double *ki, int nk,
                          const calib_lampel_options *opt,
                          double *lambda, double *fwhm, double poly[4]);

const char *calib_lampel_strerror(int rc);

#ifdef __cplusplus
}
#endif

#endif
