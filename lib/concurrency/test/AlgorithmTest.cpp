#include <gtest/gtest.h>

#include <algorithm>
#include <numeric>
#include <vector>

#include "vanadium/lib/concurrency/Algorithm.h"

namespace {

using namespace vanadium::lib::concurrency;

struct ParallelForTest : public ::testing::Test {};

TEST_F(ParallelForTest, Sum) {
  constexpr int kN = 10000;
  std::vector<int> data(kN);
  std::ranges::iota(data, 1);

  std::atomic<int> sum{0};

  ParallelFor(data, [&](int v) {
    sum.fetch_add(v, std::memory_order_relaxed);
  });

  EXPECT_EQ(sum.load(), (kN * (kN + 1)) / 2);
}

TEST_F(ParallelForTest, EachElementProcessedExactlyOnce) {
  std::vector<int> data(300);
  std::ranges::iota(data, 1);

  std::mutex m;
  std::set<int> visited;

  ParallelFor(data, [&](int v) {
    std::lock_guard l(m);
    visited.insert(v);
  });

  EXPECT_EQ(visited.size(), data.size());
  for (int v : data) {
    EXPECT_TRUE(visited.contains(v));
  }
}

//

struct ParallelMapTest : public ::testing::Test {};

TEST_F(ParallelMapTest, TransformsElements) {
  std::vector<int> input{1, 2, 3, 4, 5};

  auto results = ParallelMap(input, [](int value) {
    return value * 2;
  });

  EXPECT_EQ(results, (std::vector<int>{2, 4, 6, 8, 10}));
}

TEST_F(ParallelMapTest, PreservesInputOrder) {
  std::vector<int> input{5, 4, 3, 2, 1};

  auto results = ParallelMap(input, [](int value) {
    return value * value;
  });

  EXPECT_EQ(results, (std::vector<int>{25, 16, 9, 4, 1}));
}

TEST_F(ParallelMapTest, EmptyRange) {
  std::vector<int> input;

  auto results = ParallelMap(input, [](int value) {
    return value * 2;
  });

  EXPECT_TRUE(results.empty());
}

TEST_F(ParallelMapTest, SingleElement) {
  std::vector<int> input{42};

  auto results = ParallelMap(input, [](int value) {
    return std::to_string(value);
  });

  EXPECT_EQ(results.size(), 1);
  EXPECT_EQ(results[0], "42");
}

}  // namespace
