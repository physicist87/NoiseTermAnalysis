#ifndef _NoiseTerm_

#define _NoiseTerm_
  
#include <set>
#include <string>
#include <cassert>
#include <map>
#include <vector>
#include <string>
#include <TF1.h>
#include <TH1.h>
#include <TH1F.h>
#include <TH2F.h>
#include <TH3F.h>
#include <TH1D.h>
#include <TH2D.h>
#include <TH3D.h>
#include <TAxis.h>
#include <TProfile.h>
#include <TGraphErrors.h>
#include "TLorentzVector.h"
#include "TRandom.h"
#include "TRandom1.h"
#include "TRandom3.h"
  
#include "analysis/NoiseTree.h"
#include "./TextReader/TextReader.hpp"
#include "LumiReWeighting.h"
#include "./NoiseTermCorrections.hpp"

using namespace std;

Double_t fJEC(Double_t *x, Double_t *p);

// ---- PF-type / HCAL-depth decomposition of the random cones (Mikko stages 2-4) ----
// PF candidates are grouped as: CH = charged hadron (pf_type 0+1), NH = neutral hadron (2),
// PH = photon (3), HFH = HF hadron (4), HFE = HF EM (5), OTH = lepton+untracked (6,7; closure only).
enum PFGroup { gCH = 0, gNH, gPH, gHFH, gHFE, gOTH, kNGrp };
static const int kNDepth = 7;      // HCAL depth 1..7
static const int kNPair  = 10;     // 2D correlation pairs: (CH,NH) (CH,PH) (NH,PH) (HFH,HFE), v8: + tracker x HF (CH,NH,PH) x (HFH,HFE)
// cone sum mode: 0 = PUPPI-weighted, 1 = raw (all PF), 2 = CHS (PF types 1-5, weight 1),
// v9: 3 = CHSPV0 (weight 1, drop only charged PF attached to a pileup vertex: keep pf_vtxIdx <= 0).
// Mode 2 removes every vertex-attached charged PF; in the ntuple a charged PF with pf_vtxIdx == -1 is
// pf_type 1 (chu), so mode 2 is the same as "keep charged only if pf_vtxIdx == -1".
// Mode 3 needs the pf_vtxIdx branch and is booked/filled only when the input tree has it.
static const int kNMode   = 4;
static const int kNModeV8 = 3;     // modes available without pf_vtxIdx
// v9: AK4 PUPPI jet veto of random cone pairs (Mikko): veto the pair if a jet with
// corrected pT > kJetVetoPt is within dR < kJetVetoDR of either cone axis.
static const double kJetVetoPt = 15.0;
static const double kJetVetoDR = 0.8;

struct RandCone {   
    double diff_;
    int num_pfcan_rc1;
    int num_pfcan_rc2;
    bool findRC;
    TLorentzVector rc1;
    TLorentzVector rc2; 
    TLorentzVector vecrc1;
    TLorentzVector vecrc2; 
    // Per-group ET sums inside each cone (before JEC): gP* = PUPPI-weighted (pf_et*pf_puppiW),
    // gR* = raw (pf_et). Same for the HCAL depths: dP*/dR* = sum(pf_et*pf_hcalDepthK [*pf_puppiW]).
    // nHad/depFrac* : diagnostics for the pf_hcalDepthK meaning (mean over hadronic PF of sum_K depthK).
    double gP1[kNGrp] = {}, gP2[kNGrp] = {}, gR1[kNGrp] = {}, gR2[kNGrp] = {};
    double dP1[kNDepth] = {}, dP2[kNDepth] = {}, dR1[kNDepth] = {}, dR2[kNDepth] = {};
    // gC*/dC* = CHS sums (pf_et of PF types 1-5 with weight 1), same cone pair as the PUPPI one.
    double gC1[kNGrp] = {}, gC2[kNGrp] = {}, dC1[kNDepth] = {}, dC2[kNDepth] = {};
    // v9: gV*/dV* = CHSPV0 sums (weight 1, all PF except charged PF with pf_vtxIdx >= 1).
    double gV1[kNGrp] = {}, gV2[kNGrp] = {}, dV1[kNDepth] = {}, dV2[kNDepth] = {};
    double depFrac1 = 0, depFrac2 = 0;
    int nHad1 = 0, nHad2 = 0;
};


class NoiseTerm : public NoiseTree 
{
   public:
      //declare functions
      NoiseTerm(TTree *tree=0, int rndseed=0, string ConfName="");
      //NoiseTerm(TTree *tree=0,  string ConfName="");
      virtual ~NoiseTerm();

      //basic frame
      virtual void Loop();
      void Start();
      void End();

      //user define functions
      void SetOutputFileName(char* studyname, char *outname);
      void DeclareDefHistos();
      void DeclareHistos(int index);
      //void SetRandomCone();      
      int FindIndexNPU(float npu_);
      //double SetRandomCone(int idx);      
      //double SetRandomCone();      
      RandCone SetRandomCone(double upperEta, double lowerEta);
      float getdR(float eta1, float eta2, float phi1, float phi2);
      bool Trigger();      
      double GetPreScaleFactor();
      bool IsPFCHS(int itype); 
      bool IsPFCHSPV0(int itype, int vtxIdx);
      void SetPuppiJetsForVeto();
      bool IsNearPuppiJet(double eta, double phi);
      void BookJetVetoHistos(int index, int i, const TString &npustr);
      void FillJetVetoHistos(int ieta, int islot, const RandCone &rc, double jec1, double jec2, double w);
      void BookPFTypeHistos(int index, int i, const TString &npustr);
      void FillPFTypeHistos(int ieta, int islot, const RandCone &rc, double jec1, double jec2, double w);
//      Double_t fJEC(Double_t *x, Double_t *p);
 
   private:
      //put variables that you want
      char *studydir;
      char *outfile;
      TFile *fout;
      vector<TFile *>v_fout;
      //TFile *v_fout[15];
      TextReader *SSBConfReader;
      NoiseTermCorrections* corrections_; // JEC + jet veto map (correctionlib)
      bool isMC;
      // v9: optional ntuple content (auto-disabled for older ntuples)
      bool hasVtx_;        // pf_vtxIdx present -> CHSPV0 mode
      int nMode_;          // number of active cone sum modes (kNModeV8 or kNMode)
      bool hasJetPuppi_;   // jetpuppi_* present -> AK4 PUPPI jet veto histograms
      std::vector<double> vetoJetEta_, vetoJetPhi_;   // AK4 PUPPI jets above kJetVetoPt in this event
      bool doPUCor;
      bool doPreSC;
      TString JetType_;
      int num_trig;

      double evtWeight;

      // Declare user variables
      std::vector<std::string> trigName;
      std::vector<int> v_idx; //Channel_Idx
      std::vector<int> v_pf_RC1_idx; //Channel_Idx
      std::vector<int> v_pf_RC2_idx; //Channel_Idx
      TRandom* rand; // To obtain random variable in phi direction// 
      //TRandom3* r; // To obtain random variable in phi direction// 
      TRandom3 r;
      TRandom *r1;//=new TRandom1();
      edm::LumiReWeighting *puweight;
      double puWieght;
      double upperEta;
      double lowerEta;
      double RCone;
      string PUMCFile;//=new TRandom1();
      string PUDATAFile;//=new TRandom1();
      enum Flavor{ chm = 0, chu, nh, ne, hfh, hfe, lep, untrk, numFlavors};
      vector<TString> v_EtaBins;

   public:
      //declare histograms

      TH1D *h_puWeight;
      TH1D *h_Mu[9];
      TH1D *h_NPV[9];

      TH1D *h_PF_pt[9];
      TH1D *h_PF_eta[9];
      TH1D *h_PF_phi[9];
      TH1D *h_PF_energy[9];


      TH1D *h_mu[20][9];
      TH1D *h_pvx[20][9];

      //TH2D *h_pvx_vs_mu[20][9];
      //TH2D *h_mu_vs_pvx[20][9];
      TH1D *h_rho[20][9];
      TH1D *h_Num_pf_RC1[20][9];
      TH1D *h_Num_pf_RC2[20][9];
      TH1D *hConeEta[20][9];
      TH1D *h_Noise_Diff[20][9];
      TH1D *h_Noise_Rho_Diff[20][9];
      TH1D *h_Noise_Avg[20][9];
      // Delta pT split by the pT of the two cones (cut splitPtCut): cat1 = both below, cat2 = RC1 below / RC2 above,
      // cat3 = RC1 above / RC2 below, cat4 = both above. Index [eta bin][nPU bin][category 0..3].
      TH1D *h_Noise_Diff_cat[20][9][4];

      TH1D *h_Debug_Phi1[20][9];
      TH1D *h_Debug_Phi2[20][9];
      TH1D *h_Debug_Eta1[20][9];
      TH1D *h_Debug_Eta2[20][9];

      TH2D *h_Debug_Eta1vsPhi1[20][9];
      TH2D *h_Debug_Eta2vsPhi2[20][9];
      //TH2D *h_Debug_Phi1vsPhi2[20][9];
      //TH2D *h_Debug_Eta1vsEta2[20][9];

      //TH2D *h_RC1_ptvsRC2_pt[20][9];
      //TH2D *h_RC1_ptvsDiff[20][9];
      //TH2D *h_RC2_ptvsDiff[20][9];

      TH1D *h_RC_Del_phi[20][9];
      TH1D *h_RC_Del_eta[20][9];
      TH2D *h_RC_Phi1vsPhi2[20][9];
      TH2D *h_RC_Eta1vsEta2[20][9];
      TH2D *h_Noise_DiffvsRCpt1[20][9];
      TH2D *h_Noise_DiffvsRCpt2[20][9];

      TH1D *h_RC1_pt[20][9];
      TH1D *h_RC2_pt[20][9];
      TH1D *h_RC1_eta[20][9];
      TH1D *h_RC2_eta[20][9];
      TH1D *h_RC1_phi[20][9];
      TH1D *h_RC2_phi[20][9];
      TH1D *h_RC1_energy[20][9];
      TH1D *h_RC2_energy[20][9];
      TH1D *h_RC1_Cor[20][9];
      TH1D *h_RC2_Cor[20][9];

      TH2D *h_JetVeto;

      // ---- PF-type / HCAL-depth decomposition. Last index m: 0 = PUPPI-weighted, 1 = raw (unweighted), 2 = CHS ----
      // dPT per group (+ [kNGrp] = sum over all groups), RC1-RC2, after JEC (same factor as the total).
      TH1D *h_dPT_grp[20][9][kNGrp + 1][kNMode];
      // ET of each cone per group (RC1 and RC2 both filled), after JEC.
      TH1D *h_ET_grp[20][9][kNGrp + 1][kNMode];
      // <(dPT)^2> vs mean ET of the two cones, per group: RMS = sqrt(<d^2>/2) as a function of the mean.
      TProfile *p_d2VsAvg_grp[20][9][kNGrp + 1][kNMode];
      // dPT per HCAL depth (ET * depth fraction), RC1-RC2, after JEC.
      TH1D *h_dPT_depth[20][9][kNDepth][kNMode];
      // ET of each cone per HCAL depth (RC1 and RC2 both filled), after JEC.
      TH1D *h_ET_depth[20][9][kNDepth][kNMode];
      // <(dPT)^2> vs mean ET of the two cones, per HCAL depth.
      TProfile *p_d2VsAvg_depth[20][9][kNDepth][kNMode];
      // 2D (dPT_A, dPT_B) for the correlation of the fluctuations of two groups.
      TH2D *h2_dPT_pair[20][9][kNPair][kNMode];
      // v8: dPT per group / per HCAL depth WITHOUT the pairs where both cones are empty for that group/depth
      // (empty = cone sum of w*ET of that group/depth exactly 0; for CHS w = 1). Same binning as h_dPT_grp/h_dPT_depth.
      TH1D *h_dPT_grpNZ[20][9][kNGrp][kNMode];
      TH1D *h_dPT_depthNZ[20][9][kNDepth][kNMode];
      // v8: weighted pair counts: bin 1 = all pairs, bins 2..kNGrp+1 = both cones empty per group,
      // bins kNGrp+2..kNGrp+kNDepth+1 = both cones empty per HCAL depth. f0 = bin(k)/bin(1).
      TH1D *h_NEmpty[20][9][kNMode];
      // Total over all groups WITHOUT the JEC factor (2025 has no AK4PFchs JEC): dPT RC1-RC2 and cone ET.
      TH1D *h_dPT_noJEC[20][9][kNMode];
      TH1D *h_ET_noJEC[20][9][kNMode];
      // v8: dPT RC1-RC2 per group and per HCAL depth WITHOUT the JEC factor (all pairs).
      TH1D *h_dPT_grpNoJEC[20][9][kNGrp][kNMode];
      TH1D *h_dPT_depthNoJEC[20][9][kNDepth][kNMode];
      // mean over hadronic PF in the cone of sum_K pf_hcalDepthK/pf_energy (HCAL fraction of the candidate energy).
      TH1D *h_DepthFracMean[20][9];

      // ---- v9: definition check of the CHS modes (top file). All PF, unweighted:
      // x = pf_type 0..7, y = vertex class (0: pf_vtxIdx == -1, 1: == 0, 2: >= 1).
      // Expected: types 1-5 only in class 0, types 0 and 6 only in classes 1/2.
      TH2D *h2_PFTypeVsVtx;

      // ---- v9: AK4 PUPPI jet veto. Histograms without "JV" = before the veto (all pairs, unchanged);
      // "JV" = after the veto (pairs with no jet pTcorr > kJetVetoPt within kJetVetoDR of either cone axis).
      // h_JVCount: weighted cone pairs, bin 1 = all, bin 2 = kept after the veto.
      TH1D *h_JVCount[20][9];
      TH1D *h_Noise_Diff_JV[20][9];
      TH1D *h_RC1_pt_JV[20][9];
      TH1D *h_RC2_pt_JV[20][9];
      TH1D *h_mu_JV[20][9];
      // after the veto, per mode: dPT per group (+ ALL) and cone ET ALL with JEC, dPT and cone ET ALL without JEC
      TH1D *h_dPT_grpJV[20][9][kNGrp + 1][kNMode];
      TH1D *h_ET_JV[20][9][kNMode];
      TH1D *h_dPT_noJEC_JV[20][9][kNMode];
      // after the veto, per mode and group: dPT without JEC (PF+CHS has no own JEC)
      TH1D *h_dPT_grpNoJEC_JV[20][9][kNGrp][kNMode];
      TH1D *h_ET_noJEC_JV[20][9][kNMode];
      // event level (top file): all AK4 PUPPI jets, and the number of veto jets per event
      TH1D *h_JetPuppi_ptCorr;
      TH1D *h_JetPuppi_jec;
      TH1D *h_NVetoJets;

};

#endif

#ifdef NoiseTerm_cxx

//NoiseTerm::NoiseTerm(TTree *tree, string ConfName)
// : NoiseTree(tree) is required here - without an explicit base-class
// initializer, C++ default-constructs the NoiseTree base subobject BEFORE
// entering this body, i.e. always as NoiseTree(tree=0). NoiseTree's own
// MakeClass-generated tree==0 fallback then tries to open the hardcoded
// path of whatever file the class was generated from
// (analysis/NoiseTree.h ~line 441: an old /pnfs/knu.ac.kr/.../
// Offset_Data_Run2025F_1001.root path) to pull a dummy tree from it just to
// prime fChain - harmless on a machine where that path happens to be
// reachable (it gets overwritten a few lines down by this constructor's own
// Init(tree) call with the real chain), but a straight null-pointer
// segfault anywhere it isn't - e.g. any machine outside the KNU cluster,
// found running on Seungkyu's Mac (2026-09-15). Passing tree through here
// makes NoiseTree(tree) skip that fallback entirely.
NoiseTerm::NoiseTerm(TTree *tree, int rndseed, string ConfName) : NoiseTree(tree)
{
   if (tree == 0)
   {
      printf("ERROR: Can't find any input tree.\n");
   }
   Init(tree);
   // v9: optional branches of the 2026-style ntuples
   hasVtx_ = (fChain && fChain->GetBranch("pf_vtxIdx") != 0);
   nMode_  = hasVtx_ ? kNMode : kNModeV8;
   hasJetPuppi_ = (fChain && fChain->GetBranch("jetpuppi_pt") != 0 && fChain->GetBranch("jetpuppi_jec") != 0);
   printf("v9 options: pf_vtxIdx %s (CHSPV0 mode %s), jetpuppi %s (AK4 PUPPI jet veto %s)\n",
          hasVtx_ ? "found" : "missing", hasVtx_ ? "on" : "off",
          hasJetPuppi_ ? "found" : "missing", hasJetPuppi_ ? "on" : "off");
   rand = new TRandom();
   rand->SetSeed(8728*rndseed);
   r1 =new TRandom1();
   r1->SetSeed(8729*rndseed); 
   /// Read Text Configure file ///
   
   SSBConfReader = new TextReader();
   SSBConfReader->ReadFile(ConfName);
   SSBConfReader->ReadVariables();
   SSBConfReader->PrintoutVariables(); 

   PUMCFile = SSBConfReader->GetText( "PileUpMCFileName"     );
   PUDATAFile = SSBConfReader->GetText( "PileUpDATAFileName" );


   PUMCFile = "./pileuInfo/" + PUMCFile;
   PUDATAFile = "./pileuInfo/" + PUDATAFile;
   cout << "PUMCFile : " << PUMCFile << endl;
   cout << "PUDATAFile : " << PUDATAFile << endl;
   /// PileUp ///
   puweight   = new edm::LumiReWeighting(PUMCFile,
                                         PUDATAFile,
                                            "pileup",
                                            "pileup");
                                            //"jt0");

/*   puweight = new edm::LumiReWeighting("./pileuInfo/PileupMC_v2.root",// + PileUpMCFile,
                                            "./pileuInfo/pileup_DT_UL18.root",// + PileUpDATAFile, // mu Data
                                            //"./pileuInfo/DATAPileUp.root",// + PileUpDATAFile, // central provided 
                                            "pileup",
                                            "jt0" );*/
   cout << "ConfName !!" << ConfName << endl;
   num_trig = SSBConfReader->Size( "trigger" );
   for(int i =0; i < num_trig; ++i)                                                                                                     
   {                                                                                                                                    
      cout << SSBConfReader->GetText("trigger",i+1) << endl;                                                                            
      trigName.push_back( SSBConfReader->GetText("trigger",i+1) );                                                                      
   }    
   num_trig = SSBConfReader->Size( "trigger" );
   doPUCor = SSBConfReader->GetBool("DoPUCor"); // This is to do jer 

/*   lowerEta = SSBConfReader->GetNumber("EtabinLower");
   upperEta = SSBConfReader->GetNumber("EtabinUpper");
   cout << "lowerEta : " << lowerEta << endl;
   cout << "uppperEta : " << upperEta << endl;*/
   doPreSC =  SSBConfReader->GetBool("DoPrescale");
   cout << "SSBConfReader->SizeEtaBins "  << SSBConfReader->Size("EtaBins") << endl;
   for (int i = 0; i < SSBConfReader->Size("EtaBins"); ++i)
   {
      if (i != SSBConfReader->Size("EtaBins")-1)
      {
      TString lower = SSBConfReader->GetText("EtaBins",i+1);
      TString upper =  SSBConfReader->GetText("EtaBins",i+2);
         v_EtaBins.push_back(Form("EtaBin_%s_%s",lower.Data(),upper.Data()) );//EtaBin_0_0p5
      }
   }
  for (int i = 0; i < v_EtaBins.size(); ++i)
       cout << "v_EtaBins : " << v_EtaBins.at(i) << endl;

  JetType_ = SSBConfReader->GetText("JetType");
  RCone = SSBConfReader->GetNumber("JetCone");

  /// JEC + jet veto map (correctionlib) ///
  corrections_ = new NoiseTermCorrections(SSBConfReader);
}

NoiseTerm::~NoiseTerm()
{
   if (!fChain) return;
   delete fChain->GetCurrentFile();
   delete puweight;
   delete SSBConfReader;
   delete corrections_;
}

#endif
   

