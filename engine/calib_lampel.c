/*
 * calib_lampel.c -- C translation of QDOAS/calib MATLAB code
 *   calibrate_spectrum.m, calibrate.m, extrprop_ext.m, convtest.m
 * See calib_lampel.h and README.md.
 *
 * Internal convention: arrays are 0-based in C, but extremum POSITIONS are
 * kept 1-based (fractional pixel numbers exactly as in MATLAB), so that the
 * calibration polynomial is identical (lambda = polyval(p, px), px = 1..n).
 */
#include "calib_lampel.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BIG_NEG (-10000000.0)
#define MAX_LOOP_ITER 200000

/* ------------------------------------------------------------------------ */
/* small numerical helpers (MATLAB equivalents)                             */
/* ------------------------------------------------------------------------ */

static double mean_d(const double *x, int n)
{
  double s = 0.0;
  for (int i = 0; i < n; i++) s += x[i];
  return n > 0 ? s / n : NAN;
}

/* MATLAB std (N-1 normalisation, std of a scalar = 0) */
static double std_d(const double *x, int n)
{
  if (n == 1) return 0.0;
  if (n < 1) return NAN;
  double m = mean_d(x, n), s = 0.0;
  for (int i = 0; i < n; i++) s += (x[i] - m) * (x[i] - m);
  return sqrt(s / (n - 1));
}

/* polyval, coefficients highest degree first */
static double polyval_d(const double *p, int np, double x)
{
  double y = 0.0;
  for (int i = 0; i < np; i++) y = y * x + p[i];
  return y;
}

/* index (0-based) of the first minimum of |x[i] - v| */
static int argmin_abs(const double *x, int n, double v)
{
  int imin = 0;
  double dmin = fabs(x[0] - v);
  for (int i = 1; i < n; i++) {
    double d = fabs(x[i] - v);
    if (d < dmin) { dmin = d; imin = i; }
  }
  return imin;
}

/* convn(a, h, 'same') for vectors: central part of the full convolution,
 * full(k) = sum_j h(j) a(k-j), first returned element = full(floor(nh/2)) */
static void conv_same(const double *a, int na, const double *h, int nh, double *out)
{
  int off = nh / 2;
  for (int i = 0; i < na; i++) {
    int k = i + off;
    int jmin = k - (na - 1); if (jmin < 0) jmin = 0;
    int jmax = k < nh - 1 ? k : nh - 1;
    double s = 0.0;
    for (int j = jmin; j <= jmax; j++) s += h[j] * a[k - j];
    out[i] = s;
  }
}

/* value of array s at MATLAB index round(pos) (pos 1-based); clamped to the
 * array (MATLAB would raise an index error outside) */
static double at_round(const double *s, int n, double pos)
{
  long k = lround(pos) - 1;
  if (k < 0) k = 0;
  if (k > n - 1) k = n - 1;
  return s[k];
}

/* kcs(floor(p),1) + (p-floor(p))*(kcs(floor(p)+1,1)-kcs(floor(p),1)) */
static double interp_wl(const double *wl, int nk, double p)
{
  double f = floor(p);
  long k = (long)f - 1;
  if (k < 0) k = 0;
  if (k > nk - 2) k = nk - 2;
  return wl[k] + (p - f) * (wl[k + 1] - wl[k]);
}

/* Gaussian kernel exactly as in calibrate.m / convtest.m.
 * Returns kernel length (normalised to sum 1) or 0 on error. *ker is malloc'ed */
static int make_gauss(const double *kwl, int nk, int im1, double sigma, int compat, double **ker)
{
  int im = im1 - 1;                 /* 0-based index of kurucz(im) */
  *ker = NULL;
  if (im < 1 || im + 1 >= nk || !(sigma > 0)) return 0;
  int i2 = 0, i1 = 0;
  double d2 = INFINITY, d1 = INFINITY;
  for (int i = 0; i < nk; i++) {   /* first minimum, as MATLAB min */
    double a = fabs(kwl[i] - kwl[im] - 3 * sigma);
    double b = fabs(kwl[i] - kwl[im] + 3 * sigma);
    if (a < d2) { d2 = a; i2 = i; }
    if (b < d1) { d1 = b; i1 = i; }
  }
  int len = i2 - i1 + 1;
  /* xm = x(im - i1) (MATLAB 1-based) -> kurucz index im-1 (1-based) */
  int jm = (im1 - (i1 + 1)) - 1;    /* 0-based index into x */
  /* corrected: centre on kurucz(im) itself, i.e. the middle of the kernel,
   * otherwise the convolved Kurucz is shifted by one grid step (0.1 nm) */
  if (!compat) jm = im - i1;
  if (len < 2 || jm < 0 || jm >= len) return 0;
  double *g = malloc(len * sizeof(double));
  if (!g) return 0;
  double xm = kwl[i1 + jm], s = 0.0;
  for (int j = 0; j < len; j++) {
    double x = kwl[i1 + j];
    g[j] = exp(-(x - xm) * (x - xm) / 2 / sigma / sigma);
    s += g[j];
  }
  for (int j = 0; j < len; j++) g[j] /= s;
  *ker = g;
  return len;
}

/* ------------------------------------------------------------------------ */
/* linear least squares (Householder QR) and exact bounded LLS               */
/* ------------------------------------------------------------------------ */

/* Solve min ||A x - b|| for A (m x p, column-major, overwritten), b (m,
 * overwritten). Returns 0 ok, -1 rank deficient. */
static int lls_qr(double *A, double *b, int m, int p, double *x)
{
  if (m < p) return -1;
  double rmax = 0.0;
  for (int k = 0; k < p; k++) {
    double *ak = A + (size_t)k * m;
    double nrm = 0.0;
    for (int i = k; i < m; i++) nrm += ak[i] * ak[i];
    nrm = sqrt(nrm);
    if (nrm == 0.0) return -1;
    double alpha = ak[k] > 0 ? -nrm : nrm;
    ak[k] -= alpha;                  /* v = a - alpha e_k (stored in ak[k..]) */
    double vtv = 0.0;
    for (int i = k; i < m; i++) vtv += ak[i] * ak[i];
    for (int j = k + 1; j < p; j++) {
      double *aj = A + (size_t)j * m, s = 0.0;
      for (int i = k; i < m; i++) s += ak[i] * aj[i];
      s = 2 * s / vtv;
      for (int i = k; i < m; i++) aj[i] -= s * ak[i];
    }
    double s = 0.0;
    for (int i = k; i < m; i++) s += ak[i] * b[i];
    s = 2 * s / vtv;
    for (int i = k; i < m; i++) b[i] -= s * ak[i];
    ak[k] = alpha;                   /* R(k,k) */
    if (fabs(alpha) > rmax) rmax = fabs(alpha);
  }
  for (int k = 0; k < p; k++)
    if (fabs(A[(size_t)k * m + k]) < 1e-13 * rmax) return -1;
  for (int k = p - 1; k >= 0; k--) {
    double s = b[k];
    for (int j = k + 1; j < p; j++) s -= A[(size_t)j * m + k] * x[j];
    x[k] = s / A[(size_t)k * m + k];
  }
  return 0;
}

/* Exact solution of min ||A x - b||^2 s.t. lb <= x <= ub, p <= 4, by
 * enumeration of the 3^p faces of the box. This is what lsqcurvefit
 * (trust-region-reflective, TolFun 1e-6) converges to for these linear
 * problems. A is m x p column-major. Returns 0 ok, -1 failure. */
static int bounded_lls(const double *A, const double *b, int m, int p,
                       const double *lb, const double *ub, double *x)
{
  double sc[4], l[4], u[4], best[4], z[4];
  double bestcost = INFINITY;
  int ok = 0;
  if (p > 4 || m < p) return -1;
  for (int j = 0; j < p; j++) {      /* column scaling (keeps the box a box) */
    double s = 0.0;
    for (int i = 0; i < m; i++) s += A[(size_t)j * m + i] * A[(size_t)j * m + i];
    sc[j] = s > 0 ? sqrt(s) : 1.0;
    l[j] = lb[j] * sc[j];
    u[j] = ub[j] * sc[j];
  }
  double *As = malloc((size_t)m * p * sizeof(double));
  double *W  = malloc((size_t)m * p * sizeof(double));
  double *r  = malloc((size_t)m * sizeof(double));
  if (!As || !W || !r) { free(As); free(W); free(r); return -1; }
  for (int j = 0; j < p; j++)
    for (int i = 0; i < m; i++) As[(size_t)j * m + i] = A[(size_t)j * m + i] / sc[j];

  int ncomb = 1;
  for (int j = 0; j < p; j++) ncomb *= 3;
  for (int c = 0; c < ncomb; c++) {
    int state[4], cc = c, nf = 0, freeidx[4];
    for (int j = 0; j < p; j++) { state[j] = cc % 3; cc /= 3; }
    for (int i = 0; i < m; i++) r[i] = b[i];
    for (int j = 0; j < p; j++) {
      if (state[j] == 0) { freeidx[nf++] = j; continue; }
      z[j] = state[j] == 1 ? l[j] : u[j];
      for (int i = 0; i < m; i++) r[i] -= As[(size_t)j * m + i] * z[j];
    }
    if (nf > 0) {
      double zf[4];
      for (int k = 0; k < nf; k++)
        memcpy(W + (size_t)k * m, As + (size_t)freeidx[k] * m, m * sizeof(double));
      if (lls_qr(W, r, m, nf, zf) != 0) continue;
      int feas = 1;
      for (int k = 0; k < nf; k++) {
        int j = freeidx[k];
        double tol = 1e-12 * (fabs(l[j]) + fabs(u[j]) + 1.0);
        if (zf[k] < l[j] - tol || zf[k] > u[j] + tol) { feas = 0; break; }
        z[j] = zf[k] < l[j] ? l[j] : (zf[k] > u[j] ? u[j] : zf[k]);
      }
      if (!feas) continue;
    }
    double cost = 0.0;
    for (int i = 0; i < m; i++) {
      double e = -b[i];
      for (int j = 0; j < p; j++) e += As[(size_t)j * m + i] * z[j];
      cost += e * e;
    }
    if (cost < bestcost) { bestcost = cost; memcpy(best, z, p * sizeof(double)); ok = 1; }
  }
  free(As); free(W); free(r);
  if (!ok) return -1;
  for (int j = 0; j < p; j++) x[j] = best[j] / sc[j];
  return 0;
}

/* lsqcurvefit(@(x,xd) polyval(x,xd).*w(valid)', x0, xc(valid), yc(valid).*w(valid)', lb, ub)
 * deg = 1..3, coefficients highest first (MATLAB order). */
static const double LB[3][4] = {{0, 250}, {-0.1, 0, 250}, {-0.1, -0.1, 0, 250}};
static const double UB[3][4] = {{1, 800}, {0.1, 1, 800}, {0.1, 0.1, 1, 800}};

static int fit_poly_w(int deg, const double *xc, const double *yc, const double *w,
                      const unsigned char *valid, int ns, double *coef)
{
  int p = deg + 1, m = 0;
  for (int i = 0; i < ns; i++) m += valid[i] != 0;
  if (m < p) return -1;
  double *A = malloc((size_t)m * p * sizeof(double));
  double *b = malloc((size_t)m * sizeof(double));
  if (!A || !b) { free(A); free(b); return -1; }
  int k = 0;
  for (int i = 0; i < ns; i++) {
    if (!valid[i]) continue;
    double xp = 1.0;
    for (int j = p - 1; j >= 0; j--) { A[(size_t)j * m + k] = xp * w[i]; xp *= xc[i]; }
    b[k] = yc[i] * w[i];
    k++;
  }
  int rc = bounded_lls(A, b, m, p, LB[deg - 1], UB[deg - 1], coef);
  free(A); free(b);
  return rc;
}

/* ------------------------------------------------------------------------ */
/* extrprop_ext.m                                                           */
/* ------------------------------------------------------------------------ */

typedef struct {
  int     ntr;    /* number of "triplets" (rows of data_tr); 0 = none        */
  double *pos;    /* extr_postr[ntr], 1-based fractional pixel               */
  double *data;   /* data_tr[ntr][6][5], normalised (zero mean, unit std)    */
} extr_t;

static void extr_free(extr_t *e) { free(e->pos); free(e->data); e->pos = e->data = NULL; e->ntr = 0; }

/* properties of extremum i (0-based, 1 <= i <= m-2) */
static void extr_props(const double *pos, const double *s2, int n, int i,
                       double *ratio, double *ratioi, double *dd, double *de, double *pd)
{
  double diffl = pos[i] - pos[i - 1];
  double diffr = pos[i + 1] - pos[i];
  ratio[i] = diffr / diffl;
  double diffri = at_round(s2, n, pos[i + 1]) - at_round(s2, n, pos[i]);
  double diffli = at_round(s2, n, pos[i]) - at_round(s2, n, pos[i - 1]);
  ratioi[i] = diffri / diffli;
  dd[i] = diffri - diffli;
  de[i] = fabs(diffri) + fabs(diffli);
  if (pd) pd[i] = fabs(diffli);
}

/* neighbour search: next extremum of the same type (sign of dd) on each side,
 * and the next one after it. Returns 1 if found on both sides. */
static int extr_neighbours(const double *dd, const double *ratio, const double *ratioi,
                           int m, int i, int *pp, int *p, int *nn, int *nx)
{
  double den = -1, dep = -1;
  (void)ratioi;
  for (int j = i + 1; j <= m - 2; j++) {
    if (dd[i] * dd[j] > 0) {
      den = ratio[j] / ratio[i];
      *nx = j; *nn = j;
      for (int jj = j + 1; jj <= m - 2; jj++)
        if (dd[i] * dd[jj] > 0) { *nn = jj; break; }
      break;
    }
  }
  for (int j = i - 1; j >= 0; j--) {
    if (dd[i] * dd[j] > 0) {
      dep = ratio[j] / ratio[i];
      *p = j; *pp = j;
      for (int jj = j - 1; jj >= 0; jj--)
        if (dd[i] * dd[jj] > 0) { *pp = jj; break; }
      break;
    }
  }
  return !(den == -1 || dep == -1);
}

/* compact arrays, keeping elements with del[i] == 0; returns new size */
static int extr_compact(int m, const unsigned char *del, double *a0, double *a1,
                        double *a2, double *a3, double *a4)
{
  int k = 0;
  for (int i = 0; i < m; i++) {
    if (del[i]) continue;
    a0[k] = a0[i]; a1[k] = a1[i]; a2[k] = a2[i]; a3[k] = a3[i]; a4[k] = a4[i];
    k++;
  }
  return k;
}

/* s2: spectrum, d: its derivative (only d[0..n-1] is used), n = length(s2) */
static int extrprop_ext(const double *s2, const double *d, int n, extr_t *out)
{
  const int s = 7;
  out->ntr = 0; out->pos = out->data = NULL;
  int cap = n > 1 ? n : 1;
  double *pos = malloc(cap * sizeof(double)), *ratio = calloc(cap, sizeof(double)),
         *ratioi = calloc(cap, sizeof(double)), *dd = calloc(cap, sizeof(double)),
         *de = calloc(cap, sizeof(double)), *pd = calloc(cap, sizeof(double));
  unsigned char *del = calloc(cap, 1);
  if (!pos || !ratio || !ratioi || !dd || !de || !pd || !del) goto fail;

  /* zeros of the derivative: sund2s(i) = d(i-1)*d(i+1) < 0, i = 1+s .. n-s */
  int m = 0;
  for (int i1 = 1 + s; i1 <= n - s; i1++) {
    int i = i1 - 1;
    if (d[i - 1] * d[i + 1] < 0) {
      double ii = i1;
      if (fabs(d[i - 1] - d[i + 1]) > .0000001)
        ii = i1 + (d[i] - 0) * 2 / (d[i - 1] - d[i + 1]);
      pos[m++] = ii;
    }
  }

  /* first properties, delete extrema with small intensity step */
  for (int i = 1; i <= m - 2; i++) extr_props(pos, s2, n, i, ratio, ratioi, dd, de, pd);
  if (m > 0) { ratio[m - 1] = ratioi[m - 1] = dd[m - 1] = de[m - 1] = pd[m - 1] = 0; }
  double cutoff = 0.1 * std_d(pd, m > 0 ? m : 1);
  for (int i = 0; i < m; i++) del[i] = pd[i] < cutoff;
  if (m > 0) { del[0] = 1; del[m - 1] = 1; }
  m = extr_compact(m, del, pos, ratio, ratioi, dd, de);

  /* recalculate properties with the remaining extrema (interior only) */
  for (int i = 1; i <= m - 2; i++) extr_props(pos, s2, n, i, ratio, ratioi, dd, de, NULL);

  /* first neighbour pass: delete extrema without same-type neighbours */
  memset(del, 0, cap);
  for (int i = 1; i <= m - 2; i++) {
    int pp, p, nn, nx;
    if (!extr_neighbours(dd, ratio, ratioi, m, i, &pp, &p, &nn, &nx)) del[i] = 1;
  }
  if (m > 0) { del[0] = 1; del[m - 1] = 1; }
  m = extr_compact(m, del, pos, ratio, ratioi, dd, de);
  /* NB: properties are NOT recalculated here (as in MATLAB) */

  /* second pass: build the 6x5 descriptors */
  if (m > 2) {
    out->pos = malloc((m - 2) * sizeof(double));
    out->data = malloc((size_t)(m - 2) * 30 * sizeof(double));
    if (!out->pos || !out->data) goto fail;
  }
  int ntr = 0;
  for (int i = 1; i <= m - 2; i++) {
    int pp, p, nn, nx;
    if (!extr_neighbours(dd, ratio, ratioi, m, i, &pp, &p, &nn, &nx)) continue;
    int g[5] = {pp, p, i, nx, nn};
    double *D = out->data + (size_t)ntr * 30;
    for (int c = 0; c < 5; c++) {
      D[0 * 5 + c] = pos[g[c]];
      D[1 * 5 + c] = at_round(s2, n, pos[g[c]]);
      D[2 * 5 + c] = ratio[g[c]];
      D[3 * 5 + c] = ratioi[g[c]];
      D[4 * 5 + c] = dd[g[c]];
      D[5 * 5 + c] = de[g[c]];
    }
    for (int r = 0; r < 6; r++) {
      double mu = mean_d(D + r * 5, 5);
      for (int c = 0; c < 5; c++) D[r * 5 + c] -= mu;
      double sd = std_d(D + r * 5, 5);
      for (int c = 0; c < 5; c++) D[r * 5 + c] /= sd;
    }
    out->pos[ntr] = pos[i];
    ntr++;
  }
  out->ntr = ntr;
  free(pos); free(ratio); free(ratioi); free(dd); free(de); free(pd); free(del);
  return CALIB_OK;

fail:
  free(pos); free(ratio); free(ratioi); free(dd); free(de); free(pd); free(del);
  extr_free(out);
  return CALIB_ERR_ALLOC;
}

/* ------------------------------------------------------------------------ */
/* calibrate.m                                                              */
/* ------------------------------------------------------------------------ */

void calib_lampel_default_options(calib_lampel_options *opt)
{
  opt->matlab_compat = 1;
  opt->kurucz_center_index = 6000;
  opt->max_2nd_choices = 10;
  opt->weight_eps = 0.01;
  opt->weight_exp = 1.0;
  opt->verbose = 1;
}

const char *calib_lampel_strerror(int rc)
{
  switch (rc) {
  case CALIB_OK: return "ok";
  case CALIB_ERR_ALLOC: return "memory allocation error";
  case CALIB_ERR_INPUT: return "invalid input";
  case CALIB_ERR_NO_EXTREMA: return "no usable extrema found";
  case CALIB_ERR_FIT: return "not enough points for polynomial fit";
  case CALIB_ERR_FEW_VALID: return "fewer than 6 valid calibration points";
  case CALIB_ERR_ITER: return "outlier rejection did not converge";
  default: return "unknown error";
  }
}

typedef struct {     /* state of the matching between sun and Kurucz extrema */
  int ns, nkx;
  double *ttt;       /* ttt[i*ns + j], i Kurucz extremum, j sun extremum */
  double *Y; int *I; /* column maxima */
} match_t;

static void column_max(match_t *M, int j)
{
  double y = NAN; int ib = 0;
  for (int i = 0; i < M->nkx; i++) {   /* MATLAB max: NaN ignored, first max */
    double v = M->ttt[(size_t)i * M->ns + j];
    if (isnan(v)) continue;
    if (isnan(y) || v > y) { y = v; ib = i; }
  }
  M->Y[j] = y; M->I[j] = ib;
}

/* estimate instrument resolution (convtest.m) */
static int convtest(const double *sun2, const double *sund2, int n,
                    const double *kwl, const double *ki, int nk,
                    const double *extrsun_pos, int ns, const double *xw3,
                    double sigma_conv, const calib_lampel_options *opt, double *idealsigma)
{
  double pmin = extrsun_pos[0], pmax = extrsun_pos[0];
  for (int j = 1; j < ns; j++) {
    if (extrsun_pos[j] < pmin) pmin = extrsun_pos[j];
    if (extrsun_pos[j] > pmax) pmax = extrsun_pos[j];
  }
  int ikl = argmin_abs(kwl, nk, polyval_d(xw3, 4, pmin));   /* 0-based */
  int ikh = argmin_abs(kwl, nk, polyval_d(xw3, 4, pmax));

  int npx = n; 
  int isl = 0, ish = 0; double dl = INFINITY, dh = INFINITY;
  for (int px = 1; px <= npx; px++) {
    double w = polyval_d(xw3, 4, px);
    if (fabs(kwl[ikl] - w) < dl) { dl = fabs(kwl[ikl] - w); isl = px; }
    if (fabs(kwl[ikh] - w) < dh) { dh = fabs(kwl[ikh] - w); ish = px; }
  }
  isl -= 10; ish += 10;                 /* 1-based, enlarge interval */
  if (isl < 1) isl = 1;
  if (ish > n) ish = n;
  if (ish - isl < 2 || ikh - ikl < 2) return CALIB_ERR_NO_EXTREMA;

  extr_t E;
  int rc = extrprop_ext(sun2 + isl - 1, sund2 + isl - 1, ish - isl + 1, &E);
  if (rc) return rc;
  int cc = E.ntr > 0 ? E.ntr : 1;       /* size(data_tr,1), zeros(1,6,5) if none */
  extr_free(&E);

  double sig[22], cnt[22];
  double *kc = malloc(nk * sizeof(double)), *kd = malloc(nk * sizeof(double));
  if (!kc || !kd) { free(kc); free(kd); return CALIB_ERR_ALLOC; }
  const double dk[3] = {-1, 0, 1};
  for (int i = -1; i <= 20; i++) {
    double sigma = i == -1 ? sigma_conv : 0.1 + i / 40.0;
    double *g;
    int ng = make_gauss(kwl, nk, opt->kurucz_center_index, sigma, opt->matlab_compat, &g);
    if (!ng) { free(kc); free(kd); return CALIB_ERR_INPUT; }
    conv_same(ki, nk, g, ng, kc);
    free(g);
    conv_same(kc, nk, dk, 3, kd);
    int len = ikh - ikl + 1;
    /* MATLAB: extrprop_ext(kurucz_convt(ikl:ikh,i+3), kcsd, kcsdd) -- the
     * derivative passed is the full-spectrum one (starts at index 1) */
    const double *dptr = opt->matlab_compat ? kd : kd + ikl;
    rc = extrprop_ext(kc + ikl, dptr, len, &E);
    if (rc) { free(kc); free(kd); return rc; }
    sig[i + 1] = sigma;
    cnt[i + 1] = E.ntr > 0 ? E.ntr : 1;
    extr_free(&E);
  }
  free(kc); free(kd);

  /* xf = fit(sigmaconv', se1', 'poly3') : ordinary least squares */
  double A[22 * 4], b[22], c[4];
  for (int k = 0; k < 22; k++) {
    double xp = 1.0;
    for (int j = 3; j >= 0; j--) { A[j * 22 + k] = xp; xp *= sig[k]; }
    b[k] = cnt[k];
  }
  if (lls_qr(A, b, 22, 4, c) != 0) return CALIB_ERR_FIT;

  /* xx = min(sigmaconv):.001:max(sigmaconv); closest match of yy to cc */
  double smin = sig[0], smax = sig[0];
  for (int k = 1; k < 22; k++) { if (sig[k] < smin) smin = sig[k]; if (sig[k] > smax) smax = sig[k]; }
  long nxx = (long)floor((smax - smin) / 0.001 + 1e-10) + 1;
  double best = INFINITY, xbest = smin;
  for (long k = 0; k < nxx; k++) {
    double xx = smin + k * 0.001;
    double d = fabs(polyval_d(c, 4, xx) - cc);
    if (d < best) { best = d; xbest = xx; }
  }
  *idealsigma = xbest;
  if (opt->verbose)
    fprintf(stderr, "convtest: sun extrema %d, kurucz px %d-%d, sigma %.4f\n", cc, ikl + 1, ikh + 1, xbest);
  return CALIB_OK;
}

/* one "take the second best choice" step for sun extremum j (calibrate.m) */
static void replace_choice(match_t *M, int j, int *shifted, int max2nd,
                           const double *kwl, int nk, const double *extrkcs_pos,
                           const double *extrsun_pos, double cutoff,
                           double *xc, double *yc, unsigned char *valid)
{
  M->ttt[(size_t)M->I[j] * M->ns + j] = BIG_NEG;
  shifted[j]++;
  if (shifted[j] > max2nd)
    for (int i = 0; i < M->nkx; i++) M->ttt[(size_t)i * M->ns + j] = BIG_NEG;
  column_max(M, j);                     /* only column j changed */
  xc[j] = extrsun_pos[j];
  yc[j] = interp_wl(kwl, nk, extrkcs_pos[M->I[j]]);
  valid[j] = M->Y[j] > cutoff * mean_d(M->Y, M->ns);
}

/* max(abs(res .* sun_valid)) with res = yc - polyval(p, xc) */
static int max_res(const double *p, int np, const double *xc, const double *yc,
                   const unsigned char *valid, int ns, double *resmax)
{
  int ib = 0; double rm = -1;
  for (int j = 0; j < ns; j++) {
    double r = fabs((yc[j] - polyval_d(p, np, xc[j])) * (valid[j] ? 1.0 : 0.0));
    if (r > rm) { rm = r; ib = j; }
  }
  *resmax = rm;
  return ib;
}

static double mean_abs_res(const double *p, int np, const double *xc, const double *yc,
                           const unsigned char *valid, int ns)
{
  double s = 0; int m = 0;
  for (int j = 0; j < ns; j++)
    if (valid[j]) { s += fabs(yc[j] - polyval_d(p, np, xc[j])); m++; }
  return m ? s / m : NAN;
}

int calib_lampel_calibrate(const double *sun, int n, double sigmadef,
                           double lowwl, double highwl,
                           const double *kwl, const double *ki, int nk,
                           const calib_lampel_options *opt_in,
                           double polycal[4], double *psigma)
{
  calib_lampel_options opt;
  //if (opt_in) opt = *opt_in; else c
  calib_lampel_default_options(&opt);
  opt.kurucz_center_index=(int)nk/2;
  for (int k = 0; k < 4; k++) polycal[k] = 0.0;
  *psigma = sigmadef;
  if (!sun || !kwl || !ki || n < 20 || nk <= opt.kurucz_center_index + 1 || !(sigmadef > 0))
    return CALIB_ERR_INPUT;
  
  const double weps = opt.weight_eps, wexp = opt.weight_exp;
  const int max2nd = opt.max_2nd_choices;
  int rc = CALIB_OK;
  double sigma_conv = sigmadef;

  int kcz_minc = argmin_abs(kwl, nk, lowwl);   /* 0-based */
  int kcz_maxc = argmin_abs(kwl, nk, highwl);

  double *kcs = malloc(nk * sizeof(double)), *kcsd = malloc(nk * sizeof(double));
  double *sun2 = malloc(n * sizeof(double)), *sund2 = malloc(n * sizeof(double));
  double *g = NULL;
  extr_t ES = {0}, EK = {0};
  match_t M = {0};
  double *xc = NULL, *yc = NULL, *w = NULL;
  unsigned char *valid = NULL; int *shifted = NULL;
  if (!kcs || !kcsd || !sun2 || !sund2) { rc = CALIB_ERR_ALLOC; goto done; }

  /* convolve Kurucz with the starting Gaussian, derivative */
  int ng = make_gauss(kwl, nk, opt.kurucz_center_index, sigma_conv, opt.matlab_compat, &g);
  if (!ng) { rc = CALIB_ERR_INPUT; goto done; }
  conv_same(ki, nk, g, ng, kcs);
  const double dk[3] = {-1, 0, 1};
  conv_same(kcs, nk, dk, 3, kcsd);

  /* smoothed sun spectrum (31-point Gaussian, sigma 1 px) and derivative */
  double ccc[31], ssun = 0, ssun2 = 0;
  for (int x = 0; x <= 30; x++) ccc[x] = exp(-(x - 15.0) * (x - 15.0) / 2) / 80000000;
  conv_same(sun, n, ccc, 31, sun2);
  for (int i = 0; i < n; i++) { ssun += sun[i]; ssun2 += sun2[i]; }
  for (int i = 0; i < n; i++) sun2[i] = sun2[i] / ssun2 * ssun;
  conv_same(sun2, n, dk, 3, sund2);

  /* extrema properties */
  if ((rc = extrprop_ext(sun2, sund2, n, &ES))) goto done;
  if (kcz_maxc - kcz_minc < 2) { rc = CALIB_ERR_INPUT; goto done; } 
  if ((rc = extrprop_ext(kcs + kcz_minc, kcsd + kcz_minc, kcz_maxc - kcz_minc + 1, &EK))) goto done;
  if (ES.ntr == 0 || EK.ntr == 0) { rc = CALIB_ERR_NO_EXTREMA; goto done; } 
  for (int i = 0; i < EK.ntr; i++) EK.pos[i] += kcz_minc;   /* + kcz_minc - 1 (1-based) */

  const int ns = ES.ntr, nkx = EK.ntr;
  if (opt.verbose)
    fprintf(stderr, "calibrate: %.2f-%.2f nm, sigma %.4f, %d sun / %d kurucz extrema\n",
            lowwl, highwl, sigmadef, ns, nkx);
    
  /* correlation of all extrema pairs */
  M.ns = ns; M.nkx = nkx;
  M.ttt = malloc((size_t)ns * nkx * sizeof(double));
  M.Y = malloc(ns * sizeof(double)); M.I = malloc(ns * sizeof(int));
  xc = malloc(ns * sizeof(double)); yc = malloc(ns * sizeof(double));
  w = malloc(ns * sizeof(double)); valid = malloc(ns); shifted = calloc(ns, sizeof(int));
  if (!M.ttt || !M.Y || !M.I || !xc || !yc || !w || !valid || !shifted) { rc = CALIB_ERR_ALLOC; goto done; }
  for (int i = 0; i < nkx; i++)
    for (int j = 0; j < ns; j++) {
      const double *a = ES.data + (size_t)j * 30, *b = EK.data + (size_t)i * 30;
      double s = 0;
      for (int k = 0; k < 30; k++) s += a[k] * b[k];
      M.ttt[(size_t)i * ns + j] = s / 25;
    }
  for (int j = 0; j < ns; j++) column_max(&M, j);

  double mY = mean_d(M.Y, ns);
  double cutoff = (mY - 2 * std_d(M.Y, ns)) / mY;
  for (int j = 0; j < ns; j++) {
    xc[j] = ES.pos[j];
    yc[j] = interp_wl(kwl, nk, EK.pos[M.I[j]]);
    valid[j] = M.Y[j] > cutoff * mY;
  }

#define WEIGHTS() for (int j = 0; j < ns; j++) w[j] = 1.0 / pow(1 - M.Y[j] + weps, wexp)
#define FIT(deg, c) do { if (fit_poly_w(deg, xc, yc, w, valid, ns, c)) { rc = CALIB_ERR_FIT; goto done; } } while (0)

  WEIGHTS();
  double xw1[2], xw2[3], xw3[4], resmax, border;
  int iter;

  /* phase 1: linear fit, replace worst point by its next best match */
  FIT(1, xw1);
  border = fmax(0.25 * mean_abs_res(xw1, 2, xc, yc, valid, ns), 10);
  resmax = 100; iter = 0;
  while (resmax > border) {
    int j = max_res(xw1, 2, xc, yc, valid, ns, &resmax);
    replace_choice(&M, j, shifted, max2nd, kwl, nk, EK.pos, ES.pos, cutoff, xc, yc, valid);
    FIT(1, xw1);
    if (++iter > MAX_LOOP_ITER) { rc = CALIB_ERR_ITER; goto done; }
  }
  if (opt.verbose) fprintf(stderr, "  phase 1: %d iterations\n", iter);
  WEIGHTS();

  /* phase 2: quadratic fit, same procedure */
  FIT(2, xw2);
  border = fmax(0.25 * mean_abs_res(xw2, 3, xc, yc, valid, ns), 2 * sigma_conv);
  resmax = 100; iter = 0;
  while (resmax > border) {
    int j = max_res(xw2, 3, xc, yc, valid, ns, &resmax);
    replace_choice(&M, j, shifted, max2nd, kwl, nk, EK.pos, ES.pos, cutoff, xc, yc, valid);
    FIT(2, xw2);
    if (++iter > MAX_LOOP_ITER) { rc = CALIB_ERR_ITER; goto done; }
  }
  if (opt.verbose) fprintf(stderr, "  phase 2: %d iterations\n", iter);
  WEIGHTS();

  /* phase 3: quadratic fit, remove outliers */
  FIT(2, xw2);
  border = 0.5 * mean_abs_res(xw2, 3, xc, yc, valid, ns);
  resmax = 100; iter = 0;
  while (resmax > border) {
    int j = max_res(xw2, 3, xc, yc, valid, ns, &resmax);
    valid[j] = 0;
    FIT(2, xw2);
    iter++;
  }

  /* final cubic */
  FIT(3, xw3);
  int nvalid = 0;
  for (int j = 0; j < ns; j++) nvalid += valid[j];
  if (opt.verbose) fprintf(stderr, "  phase 3: %d removed, %d valid points\n", iter, nvalid);
  if (nvalid < 6) { rc = CALIB_ERR_FEW_VALID; goto done; }

  double idealsigma;
  if ((rc = convtest(sun2, sund2, n, kwl, ki, nk, ES.pos, ns, xw3, sigma_conv, &opt, &idealsigma)))
    goto done;
  *psigma = idealsigma;
  for (int k = 0; k < 4; k++) polycal[k] = xw3[k];

#undef WEIGHTS
#undef FIT
done:
  printf("Final rc %d\n",rc);
  free(kcs); free(kcsd); free(sun2); free(sund2); free(g);
  extr_free(&ES); extr_free(&EK);
  free(M.ttt); free(M.Y); free(M.I);
  free(xc); free(yc); free(w); free(valid); free(shifted);
  return rc;
}

/* ------------------------------------------------------------------------ */
/* calibrate_spectrum.m                                                     */
/* ------------------------------------------------------------------------ */

int calib_lampel_spectrum(const double *sun, int n, double fwhm0,
                          const double *kwl, const double *ki, int nk,
                          const calib_lampel_options *opt,
                          double *lambda, double *fwhm, double poly[4])
{
  double pc1[4], pc2[4], s1, s2;
  double sigma0 = fwhm0 / 2.3548;
  int rc = calib_lampel_calibrate(sun, n, sigma0, 220, 800, kwl, ki, nk, opt, pc1, &s1);
  if (rc) return rc;
  rc = calib_lampel_calibrate(sun, n, s1, polyval_d(pc1, 4, 1), polyval_d(pc1, 4, n),
                              kwl, ki, nk, opt, pc2, &s2);
  if (rc) return rc;
  if (lambda) for (int i = 0; i < n; i++) lambda[i] = polyval_d(pc2, 4, i + 1);
  if (fwhm) *fwhm = s2 * 2.3548;
  if (poly) for (int k = 0; k < 4; k++) poly[k] = pc2[k];
  return CALIB_OK;
}
