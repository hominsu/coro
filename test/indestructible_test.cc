#include "coro/utils/indestructible.h"

#include <gtest/gtest.h>

#include <concepts>
#include <initializer_list>
#include <map>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>

namespace {

using coro::utils::indestructible;

struct default_construct_probe {
  inline static int default_construct_count = 0;

  static void reset_counts() { default_construct_count = 0; }

  default_construct_probe() noexcept { ++default_construct_count; }
};

struct no_default_ctor {
  explicit no_default_ctor(int value) noexcept : value(value) {}

  int value = 0;
};

struct lvalue_ref_and_move_probe {
  lvalue_ref_and_move_probe(int& reference,
                            std::unique_ptr<int> payload) noexcept
      : reference(std::addressof(reference)), payload(std::move(payload)) {}

  int* reference = nullptr;
  std::unique_ptr<int> payload;
};

struct initializer_list_probe {
  initializer_list_probe(std::initializer_list<int> values, int& reference,
                         std::unique_ptr<int> payload) noexcept
      : reference(std::addressof(reference)), payload(std::move(payload)) {
    for (const int value : values) {
      sum += value;
    }
  }

  int sum = 0;
  int* reference = nullptr;
  std::unique_ptr<int> payload;
};

struct initializer_list_constructible {
  explicit initializer_list_constructible(
      std::initializer_list<int> values) noexcept {
    for (const int value : values) {
      int_sum += value;
    }
  }

  initializer_list_constructible(std::initializer_list<double> values,
                                 double extra_value) noexcept
      : extra_value(extra_value) {
    for (const double value : values) {
      double_sum += value;
    }
  }

  int int_sum = 0;
  double double_sum = 0.0;
  double extra_value = 0.0;
};

struct explicitly_move_constructible {
  explicitly_move_constructible() = default;
  explicit explicitly_move_constructible(
      explicitly_move_constructible&&) noexcept = default;
};

struct destruction_probe {
  inline static int destruction_count = 0;

  ~destruction_probe() { ++destruction_count; }
};

constexpr indestructible<int> kConstexprValue{1};
constexpr indestructible<int> kConstexprDefault{};

static_assert(*kConstexprValue == 1);
static_assert(*kConstexprValue.get() == 1);
static_assert(kConstexprValue.operator->() == kConstexprValue.get());
static_assert(*kConstexprDefault == 0);

static_assert(std::is_trivially_destructible_v<indestructible<int>>);
static_assert(!std::is_trivially_destructible_v<indestructible<std::string>>);

static_assert(std::constructible_from<indestructible<int>, int>);
static_assert(std::constructible_from<indestructible<lvalue_ref_and_move_probe>,
                                      int&, std::unique_ptr<int>>);
static_assert(std::constructible_from<indestructible<initializer_list_probe>,
                                      std::initializer_list<int>, int&,
                                      std::unique_ptr<int>>);
static_assert(
    std::constructible_from<indestructible<initializer_list_constructible>,
                            std::initializer_list<int>>);
static_assert(
    std::constructible_from<indestructible<initializer_list_constructible>,
                            std::initializer_list<double>, double>);
static_assert(
    std::is_nothrow_constructible_v<indestructible<no_default_ctor>, int>);
static_assert(!std::is_nothrow_constructible_v<indestructible<no_default_ctor>,
                                               std::string>);

TEST(IndestructibleTest, ContainedDestructorDoesNotRun) {
  destruction_probe::destruction_count = 0;
  {
    indestructible<destruction_probe> value;
    (void)value;
  }
  EXPECT_EQ(destruction_probe::destruction_count, 0);
}

TEST(IndestructibleTest, AccessorsExposeContainedMap) {
  indestructible<std::map<std::string, int>> data{
      std::map<std::string, int>{{"key1", 17}, {"key2", 19}, {"key3", 23}}};

  EXPECT_EQ(data.get(), &*data);
  EXPECT_EQ(data->at("key2"), 19);
  EXPECT_EQ((*data).at("key3"), 23);

  const auto& const_data = data;
  EXPECT_EQ(const_data.get(), &*const_data);
  EXPECT_EQ(const_data->at("key1"), 17);
}

TEST(IndestructibleTest, DefaultConstructionBuildsContainedObject) {
  default_construct_probe::reset_counts();

  [[maybe_unused]] indestructible<default_construct_probe> value;

  EXPECT_EQ(default_construct_probe::default_construct_count, 1);
}

TEST(IndestructibleTest, DefaultConstructionOfMapStartsEmpty) {
  const indestructible<std::map<std::string, int>> data;

  EXPECT_TRUE(data->empty());
  EXPECT_EQ(data.get(), &*data);
}

TEST(IndestructibleTest, DefaultConstructorAvailabilityMatchesContainedType) {
  EXPECT_TRUE((std::is_default_constructible_v<indestructible<int>>));
  EXPECT_FALSE(
      (std::is_default_constructible_v<indestructible<no_default_ctor>>));
  EXPECT_FALSE(
      (std::constructible_from<indestructible<no_default_ctor>, std::string>));
  EXPECT_TRUE((std::constructible_from<indestructible<no_default_ctor>, int>));
}

TEST(IndestructibleTest, ListInitializationBuildsContainedMap) {
  indestructible<std::map<int, int>> value{{{1, 2}}};

  EXPECT_EQ(value->at(1), 2);
}

TEST(IndestructibleTest,
     InitializerListConstructionSelectsMatchingContainedConstructor) {
  indestructible<initializer_list_constructible> ints{{1, 2, 3, 4}};
  indestructible<initializer_list_constructible> doubles{{1.25, 2.5}, 4.5};

  EXPECT_EQ(ints->int_sum, 10);
  EXPECT_DOUBLE_EQ(doubles->double_sum, 3.75);
  EXPECT_DOUBLE_EQ(doubles->extra_value, 4.5);
}

TEST(IndestructibleTest,
     SingleArgumentConstructionRespectsExplicitAndImplicitConversions) {
  EXPECT_FALSE(
      (std::is_convertible_v<explicitly_move_constructible,
                             indestructible<explicitly_move_constructible>>));
  EXPECT_TRUE((std::is_convertible_v<std::map<int, int>,
                                     indestructible<std::map<int, int>>>));
}

TEST(IndestructibleTest, VariadicConstructorPreservesReferenceCategories) {
  int number = 11;

  indestructible<lvalue_ref_and_move_probe> value{number,
                                                  std::make_unique<int>(23)};

  EXPECT_EQ(value->reference, &number);
  ASSERT_NE(value->payload, nullptr);
  EXPECT_EQ(*value->payload, 23);
}

TEST(IndestructibleTest,
     InitializerListConstructorPreservesReferenceCategories) {
  int number = 17;

  indestructible<initializer_list_probe> value{
      {1, 2, 3}, number, std::make_unique<int>(29)};

  EXPECT_EQ(value->sum, 6);
  EXPECT_EQ(value->reference, &number);
  ASSERT_NE(value->payload, nullptr);
  EXPECT_EQ(*value->payload, 29);
}

}  // namespace
