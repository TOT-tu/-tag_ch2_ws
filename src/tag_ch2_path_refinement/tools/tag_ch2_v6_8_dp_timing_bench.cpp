#include "tag_ch2_path_refinement/tag_ch2_competition.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <vector>

int main(int argc, char ** argv)
{
  const std::string out_csv = (argc > 1) ? argv[1] : "/tmp/v6_8_dp_timing.csv";
  constexpr std::size_t kSamples = 100;
  constexpr std::size_t kWarmup = 20;
  constexpr std::size_t kRepeats = 200;

  // Build 100 deterministic qualified M=4 matrices
  std::vector<tag_ch2::CostMatrix> mats4;
  mats4.reserve(kSamples);
  for (std::size_t s = 0; s < kSamples; ++s) {
    tag_ch2::CostMatrix m(4U, tag_ch2::kInfinity);
    for (std::size_t u = 0; u <= 4U; ++u) {
      for (std::size_t v = 1U; v <= 4U; ++v) {
        if (u == v) {continue;}
        m(u, v) = 1.5 + 0.11 * static_cast<double>((s * 7 + u * 5 + v * 3) % 41);
      }
    }
    mats4.push_back(std::move(m));
  }

  std::ofstream csv(out_csv);
  csv << "M,K,theoretical_relations,samples,repeats_per_sample,median_us,p95_us,checksum\n";

  for (std::size_t m_sz : {3U, 4U}) {
    std::vector<tag_ch2::CostMatrix> sub;
    sub.reserve(kSamples);
    for (const auto & full : mats4) {
      tag_ch2::CostMatrix sm(m_sz, tag_ch2::kInfinity);
      for (std::size_t u = 0; u <= m_sz; ++u) {
        for (std::size_t v = 1; v <= m_sz; ++v) {
          if (u == v) {continue;}
          sm(u, v) = full(u, v);
        }
      }
      sub.push_back(std::move(sm));
    }

    for (std::size_t k_sz : {2U, 3U}) {
      double checksum = 0.0;
      for (std::size_t w = 0; w < kWarmup; ++w) {
        auto r = tag_ch2::compute_first_target_competition(sub[w % kSamples], k_sz, 1.0e-12);
        checksum += r.costs[r.selected_first];
      }

      std::vector<double> us_samples;
      us_samples.reserve(kSamples * kRepeats);
      for (std::size_t s = 0; s < kSamples; ++s) {
        for (std::size_t rep = 0; rep < kRepeats; ++rep) {
          const auto t0 = std::chrono::steady_clock::now();
          auto r = tag_ch2::compute_first_target_competition(sub[s], k_sz, 1.0e-12);
          const auto t1 = std::chrono::steady_clock::now();
          checksum += r.costs[r.selected_first];
          const double us = std::chrono::duration<double, std::micro>(t1 - t0).count();
          us_samples.push_back(us);
        }
      }
      std::sort(us_samples.begin(), us_samples.end());
      const double med = us_samples[us_samples.size() / 2U];
      const double p95 = us_samples[static_cast<std::size_t>(0.95 * static_cast<double>(us_samples.size() - 1U))];
      csv << m_sz << "," << k_sz << "," << (m_sz * m_sz) << "," << kSamples << "," << kRepeats
          << "," << std::fixed << std::setprecision(4) << med << "," << p95 << "," << checksum << "\n";
      std::cout << "M=" << m_sz << " K=" << k_sz << " rel=" << (m_sz * m_sz)
                << " median_us=" << med << " p95_us=" << p95 << " chk=" << checksum << "\n";
    }
  }
  return 0;
}
