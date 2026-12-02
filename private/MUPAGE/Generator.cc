// The generator itself: what main() in mupage.cc used to do after argument parsing.
// The physics loop is copied verbatim; changes are marked in the comments of Generator.hh.
#include "Generator.hh"

#include <climits>
#include <cmath>
#include <cstring>  // for memset
#include <ctime>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "EventTime.hh"
#include "Muons.hh"
#include "OutputWriter.hh"
#include "Parameters.hh"

void AddLivetimeThetaRange(unsigned int thetamin, unsigned int thetamax,
                           std::vector<unsigned int> ncounter,
                           const Vec3D &enlargedCAN, Random &genrandom,
                           std::ofstream &livetime_fout, double &ilivetime,
                           double &iweight);
void CalculateLivetime(const unsigned int &thetarange,
                       std::vector<unsigned int> ncounter,
                       const Vec3D &enlargedCAN, Random &genrandom,
                       std::ofstream &livetime_fout, double &avlivetime,
                       double &eavlivetime);

void RunGenerator(Random &genrandom, OutputWriter &writer,
                  std::ofstream &livetime_fout, mupage::LivetimeResult &livetime) {
  /* create parameters for the CAN */
  Vec3D can(Zmin, Zmax, CANr);
  CANh = CANheight();

  /* the CAN have to be enlarged to avoid losing events */
  Vec3D enlargedCAN(can.x, can.y, can.z + EnlargedCANr);

  /* check on vertical depth values */
  if (weDEPTHmin() < 1.5 || weDEPTHmin() > 5.) {
    std::cout << "The chosen value of minimum vertical depth \n"
              << "(i.e., the vertical depth of CAN upper disk"
              << "with respect to the sea level) \n"
              << "is " << DEPTHmin() << " km,"
              << " equivalent to " << weDEPTHmin() << " km.w.e.\n"
              << "The parametric formulas are valid only in the range"
              << " of 1.5 to 5 km.w.e.\n"
              << "Maybe the vertical depth of the seabed DEPTHmax \n"
              << "is not enough deep.\n";

    throw std::runtime_error(
        "vertical depth outside the validity range of the parametric formulas");
  }
  if (weDEPTHmax() < 1.5 || weDEPTHmax() > 5.) {
    std::cout << "The chosen value of maximum vertical depth \n"
              << "(seabed = DEPTHmax) is " << DEPTHmax << " km,"
              << " equivalent to " << weDEPTHmax() << " km.w.e.\n"
              << "The parametric formulas are valid only in the range"
              << " of 1.5 to 5 km.w.e.\n";

    throw std::runtime_error(
        "vertical depth outside the validity range of the parametric formulas");
  }

  /* the output writer and the livetime stream are now given by the caller */
  OutputWriter *OutWrt = &writer;
  OutWrt->WriteHeader();
  /* Implementation class Muons */
  Muons muon(Qmin(), 0., MULTmin, weDEPTHmin(), genrandom);
  muon.SetParameters(DEPTHmax, enlargedCAN.x, enlargedCAN.y, enlargedCAN.z,
                     Rmin, Rmax, Emin, Emax);

  /* initialization of the counter to compute the generated events
     on the enlarged can */
  unsigned int counter = 0;

  /* initialization of counters to compute livetime */
  const unsigned int thetarange = 86;
  std::vector<unsigned int> ncounter(thetarange, 0);

  /* compute the area of the enlarged CAN (in m**2) */
  double Sz = Pi() * enlargedCAN.z * enlargedCAN.z;  //<------ upper disk
  double Sxy = 2 * enlargedCAN.z * CANh;             //<------ barrel surface

  /* compute the maximum projected area*deltaOmega using the fact that
     d(Area*deltaOmega)/d(theta) = 0 (in m**2) */
  double ALFA = atan(-Pi() * enlargedCAN.z / (2 * CANh)) * .5 + Pi() / 2.;

  /* compute the maximum number of events per unit of time */
  double halfdegree = 0.5 * DegToRad();
  double Smax = Sz * cos(ALFA) + Sxy * sin(ALFA);
  Smax = max(Sz, Smax);
  double Nmax = muon.Flux() * Smax *
                muon.SolidAngle(ALFA - halfdegree, ALFA + halfdegree);

  /* counter for events with energy lower than threshold one */
  EventTime et(events, GenTime, TimeOrder, TimeStampStart, TimeStampStop,
               &genrandom);
  double Nlow = 0;
  bool generationOK;
  double evttime;
  unsigned long i = 0;
  while (i < events) {
    generationOK = true;
    muon.SetParameters(DEPTHmax, enlargedCAN.x, enlargedCAN.y, enlargedCAN.z,
                       Rmin, Rmax, Emin, Emax);

    unsigned int m = 0;
    double phi = 0.;
    /* thetaSG means the zenith angle in the System of Generation */
    double thetaSG = 0.;
    double ctSG = 0.;
    double stSG = 0.;
    /* thetaDF means the zenith angle in the Direction-to-fly System */
    double thetaDF = 0.;
    double ctDF = 0.;
    double stDF = 0.;
    double u = 0.;
    double wedepthBundle = 0.;
    Vec3D posBundle(0., 0., 0.);

    phi = genrandom.Rndm() * 2. * Pi();

    bool loop = true;
    while (loop) {
      /* generate random the muon multiplicity */
      m = (int)(genrandom.Rndm() * (MULTmax + 1 - MULTmin)) + MULTmin;

      /* generate random the zenith (theta) angle [in radians] */
      thetaSG = genrandom.Rndm() * (Qmax() - Qmin()) + Qmin();
      ctSG = cos(thetaSG);
      stSG = sin(thetaSG);

      /* implement new parameters in the class */
      muon.Set(thetaSG, phi, m, wedepthBundle);

      /* compute the shower axis position
         on the can surface (in m) */
      posBundle = muon.axisBundleOnCAN();

      /* convert the z-position of the impact point
         in the vertical depth with respect to the sea level
         (in km.w.e.) */
      wedepthBundle = muon.Depth(posBundle.z);

      /* compute the projected area of the enlarged can
         for the generated zenith angle (in m**2) */
      double S = Sz * ctSG + Sxy * stSG;

      /* compute the number of events per unit of time
         for generated zenith angle, multiplicity and vertical depth */
      double Nproj =
          muon.Flux() * S *
          muon.SolidAngle(thetaSG + halfdegree, thetaSG - halfdegree);

      /* accept or reject event */
      u = genrandom.Rndm() * Nmax;
      if (u <= Nproj)  //<------- accept event
        loop = false;
    }

    /* compute the generated single events N*
       on upper disk of the enlarged CAN at different zenith angles */
    float fhBundle = wedepthBundle;
    float fHmin = weDEPTHmin();
    if ((fabs(fhBundle - fHmin) < 1e-6) && (m == MULTmin)) {
      ++counter;
      for (unsigned int j = 0; j < thetarange; ++j) {
        if (thetaSG * RadToDeg() > j && thetaSG * RadToDeg() <= j + 1)
          ++(ncounter[j]);
      }
    }

    /* WARNING: According with the switching of the azimuth angle,
     *          the zenith angle must be switched into
     *          theta_mu = 180 degrees - zenith
     */
    thetaDF = Pi() - thetaSG; /* in rad */
    ctDF = cos(thetaDF);
    stDF = sin(thetaDF);
    muon.Set(thetaSG, phi, m, wedepthBundle);

    /* unit vector (i.e. direction cosines) of Bundle Axis */
    double cf = cos(phi);
    double sf = sin(phi);
    Vec3D uBundle(stDF * cf, stDF * sf, ctDF);

    if (m == 1) /* single muons */
    {
      double t = 0.;
      int MuOnCAN = 0;

      /* compute the energy of single muon */
      double weight = muon.N_singlemu(Ethreshold);
      double e;

      e = muon.HoR_Energy_singlemu(Ethreshold); /* in TeV */

      if (doweighted) {
        evttime = et.GetTime();
        OutWrt->WriteEvent(i, m, posBundle, uBundle, e, &posBundle.x,
                           &posBundle.y, &posBundle.z, &e, &t, &MuOnCAN,
                           evttime, weight);
      } else if (genrandom.Rndm() < weight) {
        evttime = et.GetTime();
        OutWrt->WriteEvent(i, m, posBundle, uBundle, e, &posBundle.x,
                           &posBundle.y, &posBundle.z, &e, &t, &MuOnCAN,
                           evttime, 1);
      } else /* events under the energy of threshold */ {
        ++Nlow;
        generationOK = false;
        continue;
      }

    }

    else /* multiple muons */

    {
      double bundle_energy = 0.;
      double bundle_energy_at_can = 0.;
      std::vector<double> xMuOnLAB(m, 0.);
      std::vector<double> yMuOnLAB(m, 0.);
      std::vector<double> zMuOnLAB(m, 0.);
      std::vector<double> xMuOnCAN(m, 0.);
      std::vector<double> yMuOnCAN(m, 0.);
      std::vector<double> zMuOnCAN(m, 0.);
      std::vector<double> distance(m, 0.);
      std::vector<double> delaytime(m, 0.);
      std::vector<double> E(m, 0.);
      std::vector<double> R(m, 0.);
      std::vector<int> MuOnCAN(m, 0);

      double weight = 1;
      unsigned int lastOK = 0;  // last muon that crossed the can

      for (unsigned int l = 0; l < m; ++l) {
        /* compute the lateral spread of each muon in bundle */
        R[l] = muon.HoR_Radius();

        /* compute the position of each muon in bundle on the laboratory
           frame (in m) */
        Vec3D posMuOnLAB = muon.multimuOnLAB(posBundle, R[l]);
        xMuOnLAB[l] = posMuOnLAB.x;
        yMuOnLAB[l] = posMuOnLAB.y;
        zMuOnLAB[l] = posMuOnLAB.z;

        /* compute if the i-th muon in bundle impacts point also
           on the can surface */
        Vec3D posMuOnCAN(0., 0., 0.);
        int iok = muon.muOnCAN(posMuOnLAB, uBundle, posMuOnCAN);
        MuOnCAN[l] = iok;
        lastOK = l;
        if (iok == 0) /* muon intercepts the can */
        {
          xMuOnCAN[l] = posMuOnCAN.x;
          yMuOnCAN[l] = posMuOnCAN.y;
          zMuOnCAN[l] = posMuOnCAN.z;

          /* compute the delay time (in ns) */
          distance[l] =
              sqrt((xMuOnCAN[l] - xMuOnLAB[l]) * (xMuOnCAN[l] - xMuOnLAB[l]) +
                   (yMuOnCAN[l] - yMuOnLAB[l]) * (yMuOnCAN[l] - yMuOnLAB[l]) +
                   (zMuOnCAN[l] - zMuOnLAB[l]) * (zMuOnCAN[l] - zMuOnLAB[l]));
          if (zMuOnLAB[l] < zMuOnCAN[l]) distance[l] = -distance[l];

          delaytime[l] = distance[l] / c_light_ns; /* in ns */
        }
      }
      for (unsigned int l = 0; l < m; ++l) {
        if (MuOnCAN[l] == 0) { /* muon intercepts the can */
                               /* compute the energy of multiple muons */
          // we adjust at max only the last muon (if it crosses the can and if
          // we still need to reach the energy)
          if ((l == lastOK) && (Ethreshold - bundle_energy_at_can > 0)) {
            /* this it to fix limited weigth calculation for non weighted
             * production */
            weight = muon.N_multimu(R[l], Ethreshold - bundle_energy_at_can) /
                     muon.N_multimu(R[l], Emin);
            E[l] = muon.HoR_Energy_multimu(
                R[l], Ethreshold - bundle_energy_at_can); /* in TeV */
          } else {
            E[l] = muon.HoR_Energy_multimu(R[l], Emin);
          }
          bundle_energy += E[l];

          E[l] = muon.calcEloss(E[l], distance[l]);
          if (E[l] > Emin)
            bundle_energy_at_can += E[l];
          else
            MuOnCAN[l] = -99;  // we consider that muon did not crossed the can

        } else {
          /* muon bundle energy should contain total energy including muons not
           * intercecting the can */
          E[l] = muon.HoR_Energy_multimu(R[l], Emin);
          bundle_energy += E[l];
        }
      }

      if (bundle_energy_at_can >= Ethreshold) {
        if (doweighted) {
          evttime = et.GetTime();
          OutWrt->WriteEvent(i, m, posBundle, uBundle, bundle_energy,
                             xMuOnCAN.data(), yMuOnCAN.data(), zMuOnCAN.data(),
                             E.data(), delaytime.data(), MuOnCAN.data(),
                             evttime, weight);
        } else if (genrandom.Rndm() < weight) {
          evttime = et.GetTime();
          OutWrt->WriteEvent(i, m, posBundle, uBundle, bundle_energy,
                             xMuOnCAN.data(), yMuOnCAN.data(), zMuOnCAN.data(),
                             E.data(), delaytime.data(), MuOnCAN.data(),
                             evttime, 1);
        } else /* events under the energy of threshold */ {
          ++Nlow;
          generationOK = false;
          continue;
        }
      } else {
        Nlow += weight;
        generationOK = false;
        continue;
      }
    }
    if (generationOK) i++;
  }

  if (livetime_fout.is_open()) {
    livetime_fout << std::endl;
    livetime_fout << "Generated events: " << events << std::endl;
    livetime_fout << "Generated events with multiplicity " << MULTmin
                  << " on the upper disk of the CAN: " << counter << std::endl;
    livetime_fout << "\nEvents with energy higher than energy of threshold: "
                  << events << std::endl;
    livetime_fout << "Events with energy lower than energy of threshold: "
                  << Nlow << std::endl;
    livetime_fout << std::endl;
    livetime_fout << "theta (degrees)    N*   Delta N*    N*_MC     T (sec) "
                  << "  Delta T\n";
    livetime_fout << "******************************************************"
                  << "**********\n";
  }

  double avlivetime, eavlivetime;
  CalculateLivetime(thetarange, ncounter, enlargedCAN, genrandom, livetime_fout,
                    avlivetime, eavlivetime);
  livetime.seconds = avlivetime;
  livetime.secondsError = eavlivetime;
  OutWrt->WriteLiveTime(avlivetime, eavlivetime);

}

void AddLivetimeThetaRange(unsigned int thetamin, unsigned int thetamax,
                           std::vector<unsigned int> ncounter,
                           const Vec3D &enlargedCAN, Random &genrandom,
                           std::ofstream &livetime_fout, double &sumnum,
                           double &sumweight) {
  unsigned int rangecounter = 0;
  unsigned int erangecounter = 0;
  Muons muon(Qmin(), 0., MULTmin, weDEPTHmin(), genrandom);

  for (unsigned int jj = thetamin; jj < thetamax; ++jj)
    rangecounter += ncounter[jj];
  erangecounter = (int)(sqrt((double)rangecounter) + 0.5);
  muon.Set((double)(static_cast<double>(thetamin + thetamax) / 2. * DegToRad()),
           0., MULTmin, weDEPTHmin());
  muon.SetParameters(DEPTHmax, enlargedCAN.x, enlargedCAN.y, enlargedCAN.z,
                     Rmin, Rmax, Emin, Emax);
  double N_MC =
      muon.GAMMA((double)(thetamin)*DegToRad(), (double)(thetamax)*DegToRad());
  double ilivetime = (double)rangecounter / N_MC;
  double ielivetime = (double)erangecounter / N_MC;
  double iweight = 0;
  if (ielivetime != 0) iweight = 1. / (ielivetime * ielivetime);

  if (livetime_fout.is_open()) {
    livetime_fout.setf(std::ios::fixed | std::ios::right);
    livetime_fout << std::setw(5) << "]" << std::setw(2) << thetamin << ","
                  << thetamax << "]" << std::setw(10) << rangecounter
                  << std::setw(9) << erangecounter << std::setprecision(1)
                  << std::setw(10) << N_MC;
    livetime_fout.unsetf(std::ios::fixed);
    livetime_fout << std::setprecision(3) << std::setw(11) << ilivetime
                  << std::setprecision(1) << std::setw(10) << ielivetime
                  << " * " << std::endl;
  }

  sumnum += ilivetime * iweight;
  sumweight += iweight;
}

void CalculateLivetime(const unsigned int &thetarange,
                       std::vector<unsigned int> ncounter,
                       const Vec3D &enlargedCAN, Random &genrandom,
                       std::ofstream &livetime_fout, double &avlivetime,
                       double &eavlivetime) {
  double sumweight = 0.;
  double sumnum = 0.;

  /* range of 0 to 9 degrees */
  AddLivetimeThetaRange(0, 10, ncounter, enlargedCAN, genrandom, livetime_fout,
                        sumnum, sumweight);

  /* range of 10 to 70 degrees with bin size 2*/
  for (unsigned int jj = 10; jj < 70; jj += 2) {
    AddLivetimeThetaRange(jj, jj + 2, ncounter, enlargedCAN, genrandom,
                          livetime_fout, sumnum, sumweight);
  }

  /* range of 70 to 85 degrees */
  for (unsigned int theta = 70; theta < 85; theta += 1) {
    AddLivetimeThetaRange(theta, theta + 1, ncounter, enlargedCAN, genrandom,
                          livetime_fout, sumnum, sumweight);
  }

  avlivetime = sumnum / sumweight;
  eavlivetime = 1. / (sqrt(sumweight));

  if (livetime_fout.is_open()) {
    livetime_fout.unsetf(std::ios::scientific);
    livetime_fout << std::endl;
    livetime_fout << std::setprecision(3) << "Average livetime = ("
                  << avlivetime << " pm " << std::setprecision(1) << eavlivetime
                  << ") sec\n";
    livetime_fout << std::setprecision(3) << "                 = ("
                  << avlivetime * sTOdays() << " pm " << std::setprecision(1)
                  << eavlivetime * sTOdays() << ") days\n";
    livetime_fout << std::endl;

    livetime_fout.close();
  }
}
