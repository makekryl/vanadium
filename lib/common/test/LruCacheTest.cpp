#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "vanadium/lib/LruCache.h"

namespace {

using namespace ::testing;
using namespace vanadium::lib;

struct LruCacheTest : public ::testing::Test {
  LruCache<int, int> cache{2};
};

TEST_F(LruCacheTest, ReturnsEmptyForMissingKey) {
  EXPECT_EQ(cache.get(1), nullptr);
}

TEST_F(LruCacheTest, InsertsAndRetrievesValue) {
  cache.put(1, 100);

  EXPECT_THAT(cache.get(1), Pointee(100));
}

TEST_F(LruCacheTest, UpdatesExistingValue) {
  cache.put(1, 100);
  cache.put(1, 200);

  EXPECT_THAT(cache.get(1), Pointee(200));
}

TEST_F(LruCacheTest, EvictsLeastRecentlyUsedItem) {
  cache.put(1, 100);
  cache.put(2, 200);
  cache.put(3, 300);

  EXPECT_EQ(cache.get(1), nullptr);
  EXPECT_THAT(cache.get(2), Pointee(200));
  EXPECT_THAT(cache.get(3), Pointee(300));
}

TEST_F(LruCacheTest, GetUpdatesRecency) {
  cache.put(1, 100);
  cache.put(2, 200);

  cache.get(1);
  cache.put(3, 300);

  EXPECT_THAT(cache.get(1), Pointee(100));
  EXPECT_EQ(cache.get(2), nullptr);
  EXPECT_THAT(cache.get(3), Pointee(300));
}

TEST_F(LruCacheTest, UpdatingValueUpdatesRecency) {
  cache.put(1, 100);
  cache.put(2, 200);

  cache.put(1, 150);
  cache.put(3, 300);

  EXPECT_THAT(cache.get(1), Pointee(150));
  EXPECT_EQ(cache.get(2), nullptr);
  EXPECT_THAT(cache.get(3), Pointee(300));
}

TEST_F(LruCacheTest, EvictsExistingKey) {
  cache.put(1, 100);
  cache.put(2, 200);

  EXPECT_TRUE(cache.evict(1));
  EXPECT_EQ(cache.get(1), nullptr);
  EXPECT_THAT(cache.get(2), Pointee(200));
}

TEST_F(LruCacheTest, EvictReturnsFalseForMissingKey) {
  EXPECT_FALSE(cache.evict(42));
}

TEST(LruCacheTestS, CapacityOneEvictsPreviousItem) {
  LruCache<int, int> cache{1};

  cache.put(1, 100);
  cache.put(2, 200);

  EXPECT_EQ(cache.get(1), nullptr);
  EXPECT_THAT(cache.get(2), Pointee(200));
}

}  // namespace
