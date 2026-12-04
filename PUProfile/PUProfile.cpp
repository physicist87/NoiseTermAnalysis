////////////////////////////////////////////////////////////////////////////
//
// PUProfile
//
// Standalone, minimal companion to NoiseTermAnalysis. It reads only the
// "mu" branch (true number of pileup interactions) from the Run3 2025
// PUPPI noise-study ntuples and fills a single histogram with it - nothing
// else (no correctionlib, no JEC, no random cone search). It exists so
// pileup-profile production can run as a much lighter, faster Condor job
// than the full NoiseTerm analysis.
//
// Works for both data and MC input lists - the "mu" branch is the same
// OffsetTreeMaker branch used by NoiseTerm.cpp (analysis/NoiseTree.h,
// Float_t mu), so no per-sample branching is needed here.
//
// The output histogram is named "pileup" - matching the official
// pileupCalc.py convention (confirmed against v1_RunC.root) - so it can be
// used interchangeably with an official dataPileupHistogram-*.root file
// without any code needing to branch on which kind of file it is.
//
// Usage:
//   ./PUProfile <input_list> <output_root_file> [<trigger>]
//
//   <input_list>       one ROOT file path (local or root://) per line
//   <output_root_file> output file containing a single histogram "pileup"
//   <trigger>          optional, data only (e.g. HLT_ZeroBias): keep only events
//                      that pass a trigger whose name contains this string and
//                      fill mu with the prescale as weight - same selection and
//                      weight as NoiseTerm::Trigger() / GetPreScaleFactor().
//                      NoiseTerm weights data events by w_PU x prescale, so the
//                      PU-reweighting denominator must be prescale-weighted too.
//                      "pileup_noPS" (same events, weight 1) is written as well.
//
////////////////////////////////////////////////////////////////////////////

#include <iostream>
#include <fstream>
#include <string>

#include <TChain.h>
#include <TFile.h>
#include <TH1D.h>
#include <TString.h>
#include <TSystem.h>
#include <vector>

using namespace std;

int main(int argc, char **argv)
{
   if (argc < 3)
   {
      cout << "Usage: " << argv[0] << " <input_list> <output_root_file> [<trigger>]" << endl;
      return 1;
   }

   string inputList  = argv[1];
   string outputFile = argv[2];
   string trigName   = (argc > 3) ? argv[3] : "";
   const bool usePS  = !trigName.empty();
   if (usePS) cout << "Trigger     = " << trigName << " (prescale-weighted)" << endl;

   cout << "Input list  = " << inputList  << endl;
   cout << "Output file = " << outputFile << endl;

   ifstream listFile(inputList.c_str());
   if (!listFile.is_open())
   {
      cout << "ERROR: could not open input list: " << inputList << endl;
      return 1;
   }

   // Same tree name as NoiseTerm.cpp / main_noiseterm.cpp (analysis/NoiseTree.h).
   TChain *ch = new TChain("pf/T");

   // Every input file must open (with retries); a missing file would silently bias the profile.
   string line;
   int nFiles = 0;
   int nOpenFail = 0;
   while (getline(listFile, line))
   {
      if (line.empty()) { continue; }
      bool ok = false;
      for (int attempt = 1; attempt <= 3 && !ok; ++attempt)
      {
         TFile *ftest = TFile::Open(line.c_str());
         ok = (ftest && !ftest->IsZombie() && ftest->Get("pf/T"));
         if (ftest) { ftest->Close(); delete ftest; }
         if (!ok && attempt < 3) gSystem->Sleep(30000);
      }
      if (!ok)
      {
         cout << "FAILED_OPEN: " << line << endl;
         nOpenFail++;
         continue;
      }
      ch->Add(line.c_str());
      nFiles++;
      cout << "Added: " << line << endl;
   }
   listFile.close();

   if (nOpenFail > 0)
   {
      cout << "ERROR: " << nOpenFail << " input file(s) could not be opened, no output written." << endl;
      return 4;
   }

   cout << "Total files added: " << nFiles << endl;

   if (nFiles == 0)
   {
      cout << "ERROR: input list had no usable file entries." << endl;
      return 1;
   }

   Long64_t nEntries = ch->GetEntries();
   cout << "Total events in chain: " << nEntries << endl;

   // Only "mu" is needed - disable every other branch so xrootd reads stay
   // cheap. This is the whole point of PUProfile being separate from
   // NoiseTerm (which binds the full branch set via analysis/NoiseTree.h).
   ch->SetBranchStatus("*", 0);
   ch->SetBranchStatus("mu", 1);

   Float_t mu = 0;
   ch->SetBranchAddress("mu", &mu);

   vector<bool>   *trigger_pass = 0, *trigger_error = 0, *trigger_run = 0;
   vector<double> *trigger_prescale = 0;
   vector<string> *trigger_name = 0;
   if (usePS)
   {
      ch->SetBranchStatus("trigger_*", 1);
      ch->SetBranchAddress("trigger_pass", &trigger_pass);
      ch->SetBranchAddress("trigger_error", &trigger_error);
      ch->SetBranchAddress("trigger_run", &trigger_run);
      ch->SetBranchAddress("trigger_prescale", &trigger_prescale);
      ch->SetBranchAddress("trigger_name", &trigger_name);
   }

   // Official pileupCalc convention is 0-100 with 1 unit per bin. Extended
   // to 0-150 here since SingleNeutrino_Flat2025 is a flat-PU0to120 MC
   // sample - both the data-side and MC-side profiles use the same 0-150
   // binning so LumiReWeighting's bin-by-bin Divide() lines up cleanly;
   // the empty 100-150 tail on the data side just floors the weight there
   // to ~0, which is the desired behavior.
   //
   // Histogram name "pileup" matches the official convention (see comment
   // at the top of this file) - not "h_mu".
   TH1D *h_pileup = new TH1D("pileup", "Pileup profile;true interactions (mu);Events", 150, 0, 150);
   h_pileup->Sumw2();
   TH1D *h_noPS = new TH1D("pileup_noPS", "Pileup profile, triggered events, weight 1;true interactions (mu);Events", 150, 0, 150);
   h_noPS->Sumw2();

   Long64_t nPass = 0;
   for (Long64_t i = 0; i < nEntries; ++i)
   {
      if (ch->GetEntry(i) <= 0)
      {
         cout << "ERROR: read failure at entry " << i << ", no output written." << endl;
         return 5;
      }
      if (i % 1000000 == 0) cout << "Event " << i << endl;
      if (!usePS) { h_pileup->Fill(mu); continue; }
      // trigger pass and prescale: as NoiseTerm::Trigger() and NoiseTerm::GetPreScaleFactor()
      bool pass = false;
      double prescale = 1.;
      if (!trigger_name || !trigger_pass || !trigger_error || !trigger_run || !trigger_prescale)
      {
         cout << "ERROR: trigger branches not loaded at entry " << i << ", no output written." << endl;
         return 6;
      }
      for (size_t t = 0; t < trigger_name->size(); ++t)
      {
         if (!TString(trigger_name->at(t)).Contains(trigName.c_str())) continue;
         if (!trigger_pass->at(t) || trigger_error->at(t) || !trigger_run->at(t)) continue;
         pass = true;
         if (trigger_prescale->at(t) > prescale) prescale = trigger_prescale->at(t);
      }
      if (!pass) continue;
      nPass++;
      h_pileup->Fill(mu, prescale);
      h_noPS->Fill(mu);
   }

   cout << "Processed " << nEntries << " events." << endl;
   if (usePS) cout << "Passed " << trigName << ": " << nPass << " events, <prescale> = "
                   << (nPass > 0 ? h_pileup->GetSumOfWeights() / nPass : 0.) << endl;

   TFile *fout = new TFile(outputFile.c_str(), "RECREATE");
   h_pileup->Write();
   if (usePS) h_noPS->Write();
   fout->Close();

   cout << "Wrote output: " << outputFile << endl;

   delete ch;
   return 0;
}
