#include <iostream>
#include <string>
#include <cmath>
#include <algorithm>
#include <array>

#include <TFile.h>
#include <TTree.h>
#include <TBranch.h>
#include <TLeaf.h>
#include "DaqConfig.h"
#include <TGraph.h>
#include <TF1.h>
#include <TString.h>
#include <vector>
#include <chrono>
#include <iomanip>

using namespace std;
// #define DEBUG

// Uncomment to discard unmatched NestDAQ events.
// #define MATCH_ONLY

// --------------------------------------
// Artemis lib
// --------------------------------------
#include "TEventHeader.h"
#include "TClonesArray.h"
#include "TVDCTrackingProcessor_gr.h"
#include "TMWDCTrackingResult.h"
#include "TTimingChargeData.h"
#include "TTwoSidedPlasticData.h"
#include "TTimestampData.h"


// --------------------------------------
// SAKRA
// --------------------------------------
int merge (TString fname_gr, TString fname_sakra) {
    gInterpreter->GenerateDictionary("vector<vector<int> >", "vector");
    gInterpreter->GenerateDictionary("vector<vector<double> >", "vector");
    gInterpreter->GenerateDictionary("vector<vector<unsigned short> >", "vector");

    // -----------------------------------------------------------
    // Open Input Files
    // -----------------------------------------------------------
    TFile* babirl_fin = new TFile(fname_sakra);
    if (!babirl_fin->IsOpen() || babirl_fin->IsZombie()) {
        cerr << "[ERROR] cannot open babirl file: " << fname_sakra << endl;
        return 1;
    }

    TTree* babirl_in_tree = (TTree*)babirl_fin->Get("tree");
    if (!babirl_in_tree) {
        cerr << "[ERROR] Tree 'tree' not found in file " << fname_sakra << endl;
        return 1;
    }

    TFile* nestdaq_fin = new TFile(fname_gr);
    if (!nestdaq_fin->IsOpen() || nestdaq_fin->IsZombie()) {
        cerr << "[ERROR] cannot open nestdaq file: " << fname_gr << endl;
        return 1;
    }

    TTree* nestdaq_in_tree = (TTree*)nestdaq_fin->Get("tree");
    if (!nestdaq_in_tree) {
        cerr << "[ERROR] Tree 'tree' not found in file " << fname_gr << endl;
        return 1;
    }

    // -----------------------------------------------------------
    // I/O Cache
    // -----------------------------------------------------------
    babirl_in_tree->SetCacheSize(64 * 1024 * 1024);
    babirl_in_tree->AddBranchToCache("*", kTRUE);
    nestdaq_in_tree->SetCacheSize(64 * 1024 * 1024);
    nestdaq_in_tree->AddBranchToCache("*", kTRUE);

    uint64_t nBabirlEntries  = babirl_in_tree->GetEntries();
    uint64_t nNestdaqEntries = nestdaq_in_tree->GetEntries();

    cout << "========================================" << endl;
    cout << "[ File Info ]" << endl;
    cout << " Nestdaq entries : " << nNestdaqEntries << " (" << fname_gr << ")" << endl;
    cout << " Babirl entries  : " << nBabirlEntries  << " (" << fname_sakra << ")" << endl;
#ifdef MATCH_ONLY
    cout << " Fill Mode       : Matched events ONLY" << endl;
#else
    cout << " Fill Mode       : All NestDAQ events (unmatched filled with -9999)" << endl;
#endif


    // -----------------------------------------------------------
    // SAKRA Branch Addresses
    // -----------------------------------------------------------

    vector<vector<int>>*            rawtdc    = nullptr;
    vector<vector<double>>*         TDC       = nullptr;
    vector<vector<unsigned short>>* rawdata[N_FADC_BOARD] = {};

    UInt_t    TTT_V1190[N_V1190];
    Int_t     V1190hit[N_V1190 * V1190_CH];
    ULong64_t TTT[N_FADC_BOARD];
    Int_t     baseline[N_FADC_BOARD][FADC_CH];
    Double_t  baseline_ave[N_FADC_BOARD][FADC_CH];
    Int_t     ADC[N_FADC_BOARD][FADC_CH];
    Double_t  ADC_cor[N_FADC_BOARD][FADC_CH];
    Double_t  Energy[N_FADC_BOARD][FADC_CH];
    Double_t  Energy_cor[N_FADC_BOARD][FADC_CH];
    Int_t     PeakClk[N_FADC_BOARD][FADC_CH];
    Double_t  Amax[N_FADC_BOARD][FADC_CH];
    Int_t     MADC[N_MADC][MADC_CH];
    Double_t  Energy_MADC[N_MADC][MADC_CH];
    ULong64_t TTT_MADC[N_MADC];
    UInt_t    SIS3820_scaler[SIS3820_CH];
    ULong64_t MPV_TS[N_MPV];

    // Check fixed-size buffers before ROOT reads the first entry.
    vector<TBranch*> sakra_arrays;
    auto BindArray = [&](const char* name, auto& data) {
        TBranch* branch = babirl_in_tree->GetBranch(name);
        TLeaf* leaf = branch ? branch->GetLeaf(name) : nullptr;
        if (!leaf || leaf->GetLeafCount() ||
            leaf->GetLenStatic() * leaf->GetLenType() != sizeof(data) ||
            babirl_in_tree->SetBranchAddress(name, data) < 0) {
            cerr << "[ERROR] Missing or incompatible SAKRA branch: " << name << endl;
            return false;
        }
        sakra_arrays.push_back(branch);
        return true;
    };

    if (babirl_in_tree->SetBranchAddress("rawtdc", &rawtdc) < 0) return 1;
    if (babirl_in_tree->SetBranchAddress("TDC", &TDC) < 0) return 1;
    if (!BindArray("TTT_V1190", TTT_V1190)) return 1;
    if (!BindArray("V1190hit", V1190hit)) return 1;
    if (!BindArray("TTT", TTT)) return 1;
    if (!BindArray("baseline", baseline)) return 1;
    if (!BindArray("baseline_ave", baseline_ave)) return 1;
    if (!BindArray("ADC", ADC)) return 1;
    if (!BindArray("ADC_cor", ADC_cor)) return 1;
    if (!BindArray("Energy", Energy)) return 1;
    if (!BindArray("Energy_cor", Energy_cor)) return 1;
    if (!BindArray("PeakClk", PeakClk)) return 1;
    if (!BindArray("Amax", Amax)) return 1;
    if (!BindArray("MADC", MADC)) return 1;
    if (!BindArray("Energy_MADC", Energy_MADC)) return 1;
    if (!BindArray("TTT_MADC", TTT_MADC)) return 1;
    if (!BindArray("SIS3820_scaler", SIS3820_scaler)) return 1;
    if (!BindArray("MPV_TS", MPV_TS)) return 1;

    for (int board = 0; board < N_FADC_BOARD; ++board) {
        if (babirl_in_tree->SetBranchAddress(Form("rawdata_%d", board), &rawdata[board]) < 0) return 1;
    }

    TBranch* b_MPV_TS = babirl_in_tree->GetBranch("MPV_TS");
    if (!b_MPV_TS) {
        cerr << "[ERROR] Branch 'MPV_TS' not found in babirl tree." << endl;
        return 1;
    }

    // -----------------------------------------------------------
    // GR(Nestdaq) Branch Addresses
    // -----------------------------------------------------------

    art::TEventHeader* eventheader          = nullptr;
    TClonesArray*      babirl_ref_timestamp = nullptr;

    nestdaq_in_tree->SetBranchAddress("eventheader",          &eventheader);
    nestdaq_in_tree->SetBranchAddress("babirl_ref_timestamp", &babirl_ref_timestamp);

    TBranch* b_babirl_ref_timestamp = nestdaq_in_tree->GetBranch("babirl_ref_timestamp");
    if (!b_babirl_ref_timestamp) {
        cerr << "[ERROR] Branch 'babirl_ref_timestamp' not found in nestdaq tree." << endl;
        return 1;
    }

    // -----------------------------------------------------------
    //  Search Offset Val
    // -----------------------------------------------------------
    cout << "\n[ Searching Initial Offset ]" << endl;
    const Double_t babirl_clk_freqency = 100.0;                     // MHz
    const Double_t TTTtoTime = 1.0e3 / babirl_clk_freqency;         // ns per tick
    const Double_t first_window = 20.0;                             // ns
    const Double_t second_window = 50.0;                            // ns
    const Double_t window = 100.0;                                  // ns
    const size_t checkEvtn = 10;          // Valid NestDAQ timestamps after the initial three
    const size_t requiredMatches = 9;     // Allow one miss, also for shorter runs
    const size_t maxBabirlSkips = 100000;
    const size_t searchEvtn = std::min<uint64_t>(100000, nBabirlEntries);
    vector<Double_t> nestdaq_ts;
    Double_t last_nestdaq_ts = 0.0;

    // -----------------------------------------------------------
    //  Preload Timestamps to Memory
    // -----------------------------------------------------------
    cout << "\n[ Pre-loading Timestamps into Memory... ]" << endl;
    vector<ULong64_t> cached_babirl_ts(nBabirlEntries, 0);
    for (uint64_t i = 0; i < nBabirlEntries; ++i) {
        if (b_MPV_TS->GetEntry(i) <= 0) {
            cerr << "[ERROR] Cannot read MPV_TS at entry " << i << endl;
            return 1;
        }
        cached_babirl_ts[i] = MPV_TS[0];
    }

    vector<Double_t> cached_nestdaq_ts(nNestdaqEntries, 0.0);
    vector<bool>     cached_nestdaq_has_ts(nNestdaqEntries, false);
    for (uint64_t i = 0; i < nNestdaqEntries; ++i) {
        if (b_babirl_ref_timestamp->GetEntry(i) <= 0) {
            cerr << "[ERROR] Cannot read babirl_ref_timestamp at entry " << i << endl;
            return 1;
        }
        if (babirl_ref_timestamp && babirl_ref_timestamp->GetEntriesFast() > 0) {
            auto* ts = (art::TTimestampData*)babirl_ref_timestamp->At(0);
            if (!ts) continue;
            cached_nestdaq_ts[i] = ts->GetTimestamp();
            if (!std::isfinite(cached_nestdaq_ts[i]) ||
                (!nestdaq_ts.empty() && cached_nestdaq_ts[i] < last_nestdaq_ts)) {
                cerr << "[ERROR] Invalid NestDAQ timestamp at entry " << i << endl;
                return 1;
            }
            last_nestdaq_ts = cached_nestdaq_ts[i];
            if (nestdaq_ts.size() < 3 + checkEvtn) nestdaq_ts.push_back(cached_nestdaq_ts[i]);
            cached_nestdaq_has_ts[i] = true;
        }
    }
    cout << " Pre-loading complete." << endl;

    // -----------------------------------------
    // Find three distinct Babirl entries in chronological order.
    if (nestdaq_ts.size() < 3 || searchEvtn < 3) {
        cerr << "[ERROR] Not enough timestamps for initial synchronization." << endl;
        return 1;
    }

    const Double_t nestdaq_timestamp_offset = nestdaq_ts.at(0);
    const Double_t nestdaq_first_diff = nestdaq_ts.at(1) - nestdaq_ts.at(0);
    const Double_t nestdaq_second_diff = nestdaq_ts.at(2) - nestdaq_ts.at(1);
    vector<Double_t> babirl_ts(searchEvtn);
    for (size_t i = 0; i < searchEvtn; i++) {
        babirl_ts[i] = cached_babirl_ts[i] * TTTtoTime;
    }
    if (!std::is_sorted(cached_babirl_ts.begin(), cached_babirl_ts.end())) {
        cerr << "[ERROR] Babirl timestamps are out of order." << endl;
        return 1;
    }

    // Both passes use times relative to the first matched pair, in ns.
    enum MatchResult { kPairMatched, kSkipBabirl, kSkipNestdaq };
    auto matchTimestamp = [&](size_t idx, Double_t offset, Double_t nestdaq_time,
                              Double_t& correction, Double_t& residual) {
        const Double_t babirl_time = cached_babirl_ts[idx] * TTTtoTime - offset;
        residual = babirl_time - nestdaq_time - correction;
        if (residual <= -window) return kSkipBabirl;
        if (residual >= window) return kSkipNestdaq;

        // Look past equal timestamps when searching for a closer candidate.
        if (residual < 0 && idx + 1 < nBabirlEntries) {
            auto next = cached_babirl_ts.begin() + idx + 1;
            if (*next == cached_babirl_ts[idx]) {
                next = upper_bound(next, cached_babirl_ts.end(), cached_babirl_ts[idx]);
            }
            if (next != cached_babirl_ts.end()) {
                const Double_t next_time = *next * TTTtoTime - offset;
                if (fabs(next_time - nestdaq_time - correction) < fabs(residual)) {
                    return kSkipBabirl;
                }
            }
        }
        correction += residual;
        return kPairMatched;
    };

    const size_t trial_count = nestdaq_ts.size() - 3;
    const size_t allowed_misses = checkEvtn - requiredMatches;
    const size_t required = trial_count > allowed_misses ? trial_count - allowed_misses : 0;
    auto trialMatches = [&](size_t first, size_t third) {
        const Double_t offset = babirl_ts[first];
        // After the third pair the accumulated correction equals its time difference.
        Double_t correction = (babirl_ts[third] - offset)
                            - (nestdaq_ts[2] - nestdaq_timestamp_offset);
        Double_t residual = 0.0;
        size_t matches = 0;
        size_t skipped = 0;
        size_t idx = third + 1;
        size_t n = 3;
        while (idx < nBabirlEntries && n < nestdaq_ts.size()) {
            const Double_t nestdaq_time = nestdaq_ts[n] - nestdaq_timestamp_offset;
            const auto result = matchTimestamp(idx, offset, nestdaq_time, correction, residual);
            if (result == kSkipBabirl) {
                idx++;
                skipped++;
                if (skipped > maxBabirlSkips) break;
                continue;
            }
            if (result == kPairMatched) {
                matches++;
                idx++;
                skipped = 0;
            }
            n++;
            if (matches + nestdaq_ts.size() - n < required) break;
        }
        return matches;
    };

    Bool_t detOffsetVal = false;
    Bool_t stop_search = false;
    size_t best_matches = 0;
    std::array<size_t, 3> initial_entries{};
    for (size_t i = 0; i + 2 < searchEvtn && !stop_search; i++) {
        const Double_t second_time = babirl_ts[i] + nestdaq_first_diff;
        auto second = upper_bound(babirl_ts.begin() + i + 1, babirl_ts.end(),
                                  second_time - first_window);
        for (; !stop_search && second != babirl_ts.end() && *second < second_time + first_window; ++second) {
            const Double_t third_time = *second + nestdaq_second_diff;
            auto third = upper_bound(second + 1, babirl_ts.end(), third_time - second_window);
            for (; third != babirl_ts.end() && *third < third_time + second_window; ++third) {
                const size_t third_idx = third - babirl_ts.begin();
                const size_t matches = trialMatches(i, third_idx);
                if (matches < required) continue;
                if (detOffsetVal && matches <= best_matches) continue;
                best_matches = matches;

                initial_entries[0] = i;
                initial_entries[1] = second - babirl_ts.begin();
                initial_entries[2] = third_idx;
                detOffsetVal = true;
                // With limited evidence, keep looking for a perfect match.
                if (trial_count == checkEvtn || matches == trial_count) {
                    stop_search = true;
                    break;
                }
            }
        }
    }

    if (!detOffsetVal) {
        cerr << "[ERROR] Could not determine initial offset." << endl;
        return 1;
    }
    cout << " Trial matches: " << best_matches << "/" << trial_count << endl;
    if (best_matches == 0) {
        cerr << "[WARNING] Initial offset supported only by the first three pairs." << endl;
    }
    const size_t babirl_first_matchedEvtn = initial_entries[0];
    const Double_t babirl_timestamp_offset = babirl_ts.at(babirl_first_matchedEvtn);
    cout << " Babirl   Evtn: " << babirl_first_matchedEvtn
         << " Timestamp Offset : " << babirl_timestamp_offset << endl;

    // -----------------------------------------------------------
    // Output Tree
    // -----------------------------------------------------------
    TString outName = fname_gr;

#ifdef MATCH_ONLY
    TString output_file = outName.ReplaceAll("run", "merge_matched");
#else
    TString output_file = outName.ReplaceAll("run", "merge");
#endif

    if (output_file == fname_gr || output_file == fname_sakra) {
        cerr << "[ERROR] Output path matches an input file: " << output_file << endl;
        return 1;
    }
    TFile* fout = new TFile(output_file, "RECREATE");
    if (fout->IsZombie()) return 1;
    cout << " Creating Output File: " << output_file << endl;
    cout << "========================================" << endl;
    TTree *out_tree = nestdaq_in_tree->CloneTree(0);
    out_tree->SetMaxTreeSize(100000000000LL);
    out_tree->SetAutoFlush(500000);
    out_tree->SetAutoSave(500000);

    ULong64_t timestamp_babirl, babirl_evtn, nestdaq_evtn;
    Double_t timestamp_nestdaq;

    Bool_t SAKRA_matched = false;
    out_tree->Branch("SAKRA_matched", &SAKRA_matched, "SAKRA_matched/O");

    // Reuse the analyzer leaf lists, including both dimensions and the ROOT type.
    for (TBranch* branch : sakra_arrays) {
        out_tree->Branch(branch->GetName(), branch->GetAddress(), branch->GetTitle());
    }
    out_tree->Branch("TDC", &TDC);
    out_tree->Branch("rawtdc", &rawtdc);
    for (int board = 0; board < N_FADC_BOARD; ++board) {
        out_tree->Branch(Form("rawdata_%d", board), &rawdata[board]);
    }

    // -----------------------------------------------------------
    // Event Matching Process inc Tree Fill
    // -----------------------------------------
    cout << "========================================" << endl;
    cout << "\n[ Starting Event Matching... ]" << endl;
    auto start_time = std::chrono::steady_clock::now();

    int event_match = 0;

    double time_diff = 0.0;
    size_t babirl_consecutive_skips = 0;
    int nestdaq_consecutive_skips = 0;
    Double_t driftCorrection = 0.0;

    // for debug
    ULong64_t babirl_timestamp_latest = 0;
    ULong64_t nestdaq_timestamp_latest = 0;
    int babirl_idx_latest = 0;
    int nestdaq_idx_latest = 0;

    size_t babirl_idx = babirl_first_matchedEvtn;
    size_t nestdaq_idx = 0;
    Bool_t readNestdaq = true;

    uint64_t nestdaq_with_ts_count = 0;

    auto advanceNestdaqEvt = [&]() {
        nestdaq_idx++;
        readNestdaq = true;
    };

    auto advanceBabirlEvt = [&]() {
        babirl_idx++;
    };

    auto ClearBabirlData = [&]() {
        SAKRA_matched = false;
        std::fill_n(TTT_V1190, N_V1190, (UInt_t)-9999);
        std::fill_n(V1190hit, N_V1190 * V1190_CH, (Int_t)-9999);
        std::fill_n(TTT, N_FADC_BOARD, (ULong64_t)-9999);
        std::fill_n(TTT_MADC, N_MADC, (ULong64_t)-9999);
        std::fill_n(SIS3820_scaler, SIS3820_CH, (UInt_t)-9999);
        std::fill_n(MPV_TS, N_MPV, (ULong64_t)-9999);
        for (int board = 0; board < N_FADC_BOARD; ++board) {
            std::fill_n(baseline[board], FADC_CH, -9999);
            std::fill_n(baseline_ave[board], FADC_CH, -9999);
            std::fill_n(ADC[board], FADC_CH, -9999);
            std::fill_n(ADC_cor[board], FADC_CH, -9999);
            std::fill_n(Energy[board], FADC_CH, -9999);
            std::fill_n(Energy_cor[board], FADC_CH, -9999);
            std::fill_n(PeakClk[board], FADC_CH, -9999);
            std::fill_n(Amax[board], FADC_CH, -9999);
        }
        for (int board = 0; board < N_MADC; ++board) {
            std::fill_n(MADC[board], MADC_CH, -9999);
            std::fill_n(Energy_MADC[board], MADC_CH, -9999);
        }
        if (rawtdc) rawtdc->clear();
        if (TDC) TDC->clear();
        for (auto* wave : rawdata) {
            if (wave) wave->clear();
        }
    };


    while (babirl_idx < nBabirlEntries && nestdaq_idx < nNestdaqEntries) {


      if (babirl_idx % 10000 == 0) {
	auto current_time = std::chrono::steady_clock::now();
	int elapsed_sec = std::chrono::duration_cast<std::chrono::seconds>(current_time - start_time).count();

	int min = elapsed_sec / 60;
	int sec = elapsed_sec % 60;

	cout << "\rProcessed Nestdaq: " << nestdaq_idx << "/" << nNestdaqEntries
	     << " | Matched: " << event_match
	     << " | Elapsed Time: " << std::setfill('0') << std::setw(2) << min << ":"
	     << std::setfill('0') << std::setw(2) << sec << std::setfill(' ') << flush;
      }


      if (readNestdaq) {
	if (cached_nestdaq_has_ts[nestdaq_idx]) {
	  nestdaq_with_ts_count++;
	}
      }

      readNestdaq = false;

      // Sakra Timestamp In nestdaq
      if (!cached_nestdaq_has_ts[nestdaq_idx]) {
#ifndef MATCH_ONLY
	nestdaq_in_tree->GetEntry(nestdaq_idx);
	ClearBabirlData();
	out_tree->Fill();
#endif
	advanceNestdaqEvt();
	continue;
      }

      /*** Set nestdaq (babirl ref) Timestamp ***/
      Double_t nestdaq_time = cached_nestdaq_ts[nestdaq_idx] - nestdaq_timestamp_offset;
      // Replay the exact three pairs used to seed the trial.
      if (event_match < 3) babirl_idx = initial_entries[event_match];
      Double_t babirl_time = cached_babirl_ts[babirl_idx] * TTTtoTime - babirl_timestamp_offset;
      MatchResult result = kPairMatched;
      if (event_match < 3) {
        time_diff = babirl_time - nestdaq_time - driftCorrection;
        driftCorrection = babirl_time - nestdaq_time;
      } else {
        result = matchTimestamp(babirl_idx, babirl_timestamp_offset, nestdaq_time,
                                driftCorrection, time_diff);
      }

#ifdef DEBUG
      cout << "" << endl;
      cout << "-------------------" << endl;
      cout << "babirl timestamp offset   ; " << babirl_timestamp_offset << endl;
      cout << "nestdaq timestamp offset  ; " << nestdaq_timestamp_offset << endl;
      cout << "babirl TS [ns]; " << babirl_time << endl;
      cout << "nestdaq TS [ns]; " << nestdaq_time << endl;
      cout << "time diff [ns]; " << time_diff << endl;
#endif

      if (result == kPairMatched) {
	babirl_evtn = babirl_idx;
	nestdaq_evtn = nestdaq_idx;
	timestamp_babirl = babirl_time;
	timestamp_nestdaq = nestdaq_time;

	babirl_timestamp_latest = babirl_time;
	nestdaq_timestamp_latest = nestdaq_time;
	babirl_idx_latest = babirl_idx;
	nestdaq_idx_latest = nestdaq_idx;
#ifdef DEBUG
	cout << "fill" << endl;
#endif

	nestdaq_in_tree->GetEntry(nestdaq_idx);
	if (babirl_in_tree->GetEntry(babirl_idx) <= 0) {
	    cerr << "[ERROR] Cannot read SAKRA entry " << babirl_idx << endl;
	    fout->Close();
	    return 1;
	}
	SAKRA_matched = true;

	out_tree->Fill();
	event_match++;
	advanceNestdaqEvt();
	advanceBabirlEvt();
	nestdaq_consecutive_skips = 0;
	babirl_consecutive_skips = 0;
      }

      /*** nestdaq event  ***/
      else if (result == kSkipNestdaq) {
#ifndef MATCH_ONLY
	nestdaq_in_tree->GetEntry(nestdaq_idx);
	ClearBabirlData();
	out_tree->Fill();
#endif
	advanceNestdaqEvt();
	nestdaq_consecutive_skips++;
	if (nestdaq_consecutive_skips > 5) {
	  cout << "\n[ERROR] Failed to match NESTDAQ timestamp." << endl;
	  cout << "Last matched nestdaq evtn: " << nestdaq_idx_latest << " timestamp: " <<  nestdaq_timestamp_latest << endl;
	  cout << "Last matched babirl  evtn: " << babirl_idx_latest <<  " timestamp: " << babirl_timestamp_latest<< endl;
	  cout << "--------------------------------------------" << endl;
	  fout->Close();
	  return 1;
	}
      }

      /*** babirl event ***/
      else {
	advanceBabirlEvt();
	babirl_consecutive_skips++;
	if (babirl_consecutive_skips > maxBabirlSkips) {
	  cout << "\n[ERROR] Failed to match BABIRL timestamp." << endl;
	  cout << "Last matched nestdaq evtn: " << nestdaq_idx_latest << " timestamp: " <<  nestdaq_timestamp_latest << endl;
	  cout << "Last matched babirl evtn: " << babirl_idx_latest << " timestamp: " << babirl_timestamp_latest<< endl;
	  cout << "--------------------------------------------" << endl;
	  fout->Close();
	  return 1;
	}
      }
    }

    // -----------------------------------------------------------
    // 6. Flush Remaining NestDAQ Events
    // -----------------------------------------------------------
#ifndef MATCH_ONLY
    if (nestdaq_idx < nNestdaqEntries) cout << "\n[ Flushing remaining NestDAQ events... ]" << endl;
#endif

    while (nestdaq_idx < nNestdaqEntries) {
      if (readNestdaq) {
	if (cached_nestdaq_has_ts[nestdaq_idx]) {
	  nestdaq_with_ts_count++;
	}
      }

#ifndef MATCH_ONLY
      nestdaq_in_tree->GetEntry(nestdaq_idx);
      ClearBabirlData();
      out_tree->Fill();
#endif
      advanceNestdaqEvt();
    }

    // -----------------------------------------------------------
    // Finalize Output & Print Metrics
    // -----------------------------------------------------------
    double nestdaq_match_rate = (nestdaq_with_ts_count > 0)
      ? ((double)event_match / nestdaq_with_ts_count * 100.0) : 0.0;

    double babirl_match_rate = (nBabirlEntries > 0)
      ? ((double)event_match / nBabirlEntries * 100.0) : 0.0;

    cout << "\n========================================" << endl;
    cout << "[ Matching Complete ]" << endl;
    cout << " Processed Nestdaq          : " << nestdaq_idx << " / " << nNestdaqEntries << endl;
    cout << " Processed Babirl           : " << babirl_idx << " / " << nBabirlEntries << endl;
    cout << "----------------------------------------" << endl;
    cout << " Total Matched Events       : " << event_match << endl;
    cout << " Nestdaq Valid TS Count     : " << nestdaq_with_ts_count << endl;
    cout << " Nestdaq (Valid TS) Match % : " << nestdaq_match_rate << " %" << endl;
    cout << " Babirl Match %             : " << babirl_match_rate << " %" << endl;
    cout << "========================================" << endl;


    cout << endl;
    cout << "Matching complete. Matched events: " << event_match << endl;
    cout << "Processed babirl: " << babirl_idx << ", nestdaq: " << nestdaq_idx << endl;
    cout << "Matching rate: " << (double)event_match / nBabirlEntries * 100.0 << " %" << endl;
    out_tree->Write();
    fout->Close();
    babirl_fin->Close();
    nestdaq_fin->Close();

    return 0;
}
