#include "coro/utils/slot.h"

#include <gtest/gtest.h>

#include <stdexcept>
#include <type_traits>
#include <utility>

namespace {

struct ref_qualifier_probe {};

struct tracked_value {
  inline static int value_construction_count = 0;
  inline static int destruction_count = 0;

  static void reset_counts() {
    value_construction_count = 0;
    destruction_count = 0;
  }

  static int active_count() {
    return value_construction_count - destruction_count;
  }

  explicit tracked_value(int value) noexcept : value(value) {
    ++value_construction_count;
  }
  tracked_value(const tracked_value&) = delete;
  tracked_value(tracked_value&&) = delete;
  tracked_value& operator=(const tracked_value&) = delete;
  tracked_value& operator=(tracked_value&&) = delete;
  ~tracked_value() { ++destruction_count; }

  int value = -1;
};

struct immovable_value {
  inline static int construction_count = 0;
  inline static int destruction_count = 0;

  static void reset_counts() {
    construction_count = 0;
    destruction_count = 0;
  }

  explicit immovable_value(const int value) noexcept : value(value) {
    ++construction_count;
  }
  immovable_value(const immovable_value&) = delete;
  immovable_value(immovable_value&&) = delete;
  immovable_value& operator=(const immovable_value&) = delete;
  immovable_value& operator=(immovable_value&&) = delete;
  ~immovable_value() { ++destruction_count; }

  int value = -1;
};

struct throwing_construct {
  inline static int construction_attempt_count = 0;
  inline static int destruction_count = 0;

  static void reset_counts() {
    construction_attempt_count = 0;
    destruction_count = 0;
  }

  throwing_construct() {
    ++construction_attempt_count;
    throw std::runtime_error("construct");
  }
  throwing_construct(const throwing_construct&) = delete;
  throwing_construct(throwing_construct&&) = delete;
  throwing_construct& operator=(const throwing_construct&) = delete;
  throwing_construct& operator=(throwing_construct&&) = delete;
  ~throwing_construct() { ++destruction_count; }
};

union tracked_slot_storage {
  coro::utils::slot<tracked_value> value;

  tracked_slot_storage() noexcept {}
  ~tracked_slot_storage() noexcept {}
};

union immovable_slot_storage {
  coro::utils::slot<immovable_value> value;

  immovable_slot_storage() noexcept {}
  ~immovable_slot_storage() noexcept {}
};

union throwing_slot_storage {
  coro::utils::slot<throwing_construct> value;

  throwing_slot_storage() noexcept {}
  ~throwing_slot_storage() noexcept {}
};

union void_slot_storage {
  coro::utils::slot<void> value;

  void_slot_storage() noexcept {}
  ~void_slot_storage() noexcept {}
};

int global_lvalue = 1;
int global_rvalue = 2;

int make_int() noexcept { return 3; }
int make_int_throwing() noexcept(false) { return 4; }
void make_void() noexcept {}
int& make_int_lvalue() noexcept { return global_lvalue; }
int&& make_int_rvalue() noexcept { return static_cast<int&&>(global_rvalue); }

struct throwing_default_construct {
  throwing_default_construct() noexcept(false) {}
};

static_assert(
    std::is_same_v<
        decltype(std::declval<coro::utils::slot<ref_qualifier_probe>&>().get()),
        ref_qualifier_probe&>);
static_assert(std::is_same_v<
              decltype(std::declval<coro::utils::slot<ref_qualifier_probe>&&>()
                           .get()),
              ref_qualifier_probe&&>);
static_assert(
    std::is_same_v<
        decltype(std::declval<const coro::utils::slot<ref_qualifier_probe>&>()
                     .get()),
        const ref_qualifier_probe&>);
static_assert(
    std::is_same_v<
        decltype(std::declval<const coro::utils::slot<ref_qualifier_probe>&&>()
                     .get()),
        const ref_qualifier_probe&&>);
static_assert(std::is_same_v<decltype(std::declval<coro::utils::slot<int>&>()
                                          .construct_with(&make_int)),
                             int&>);
static_assert(std::is_same_v<decltype(std::declval<coro::utils::slot<int&>&>()
                                          .construct_with(&make_int_lvalue)),
                             int&>);
static_assert(std::is_same_v<decltype(std::declval<coro::utils::slot<int&&>&>()
                                          .construct_with(&make_int_rvalue)),
                             int&&>);
static_assert(std::is_same_v<decltype(std::declval<coro::utils::slot<void>&>()
                                          .construct_with(&make_void)),
                             void>);
static_assert(noexcept(std::declval<coro::utils::slot<int>&>().construct(1)));
static_assert(
    !noexcept(std::declval<coro::utils::slot<throwing_default_construct>&>()
                  .construct()));
static_assert(noexcept(
    std::declval<coro::utils::slot<int>&>().construct_with(&make_int)));
static_assert(!noexcept(std::declval<coro::utils::slot<int>&>().construct_with(
    &make_int_throwing)));

TEST(SlotTest, ValueConstructGetAndDestruct) {
  tracked_value::reset_counts();

  coro::utils::slot<tracked_value> slot;

  auto& value = slot.construct(7);

  EXPECT_EQ(&value, &slot.get());
  EXPECT_EQ(value.value, 7);
  EXPECT_EQ(tracked_value::value_construction_count, 1);
  EXPECT_EQ(tracked_value::destruction_count, 0);
  EXPECT_EQ(tracked_value::active_count(), 1);

  slot.destruct();

  EXPECT_EQ(tracked_value::destruction_count, 1);
  EXPECT_EQ(tracked_value::active_count(), 0);
}

TEST(SlotTest, ValueConstructWithUsesCopyElision) {
  immovable_value::reset_counts();

  coro::utils::slot<immovable_value> slot;
  int factory_call_count = 0;

  const auto& value = slot.construct_with([&]() noexcept -> immovable_value {
    ++factory_call_count;
    return immovable_value{42};
  });

  EXPECT_EQ(factory_call_count, 1);
  EXPECT_EQ(value.value, 42);
  EXPECT_EQ(immovable_value::construction_count, 1);
  EXPECT_EQ(immovable_value::destruction_count, 0);

  slot.destruct();

  EXPECT_EQ(immovable_value::destruction_count, 1);
}

TEST(SlotTest, LvalueReferenceSlotAliasesOriginalObject) {
  int first = 11;
  int second = 29;

  coro::utils::slot<int&> slot;

  auto& constructed = slot.construct(first);
  EXPECT_EQ(&constructed, &first);
  EXPECT_EQ(&slot.get(), &first);

  slot.destruct();

  auto& from_factory =
      slot.construct_with([&]() noexcept -> int& { return second; });
  EXPECT_EQ(&from_factory, &second);
  EXPECT_EQ(&slot.get(), &second);

  slot.destruct();
}

TEST(SlotTest, RvalueReferenceSlotAliasesOriginalObject) {
  int first = 13;
  int second = 31;

  coro::utils::slot<int&&> slot;

  int&& constructed = slot.construct(std::move(first));
  EXPECT_EQ(&constructed, &first);

  int&& first_get = slot.get();
  EXPECT_EQ(&first_get, &first);

  slot.destruct();

  int&& from_factory = slot.construct_with(
      [&]() noexcept -> int&& { return static_cast<int&&>(second); });
  EXPECT_EQ(&from_factory, &second);

  int&& second_get = slot.get();
  EXPECT_EQ(&second_get, &second);

  slot.destruct();
}

TEST(SlotTest, VoidAndConstVoidSlotsAreUsable) {
  coro::utils::slot<void> void_slot;
  bool void_callback_called = false;

  void_slot.construct();
  void_slot.construct_with([&]() noexcept { void_callback_called = true; });
  void_slot.get();
  void_slot.destruct();

  EXPECT_TRUE(void_callback_called);

  coro::utils::slot<const void> const_void_slot;
  bool const_void_callback_called = false;

  const_void_slot.construct();
  const_void_slot.construct_with(
      [&]() noexcept { const_void_callback_called = true; });
  const_void_slot.get();
  const_void_slot.destruct();

  EXPECT_TRUE(const_void_callback_called);
}

TEST(SlotTest, SlotEmplaceAndDestroyManageLifetimeInUnionStorage) {
  tracked_value::reset_counts();

  tracked_slot_storage storage{};

  auto& value = coro::utils::slot_emplace(storage.value, 5);

  EXPECT_EQ(&value, &storage.value.get());
  EXPECT_EQ(value.value, 5);
  EXPECT_EQ(tracked_value::value_construction_count, 1);
  EXPECT_EQ(tracked_value::destruction_count, 0);
  EXPECT_EQ(tracked_value::active_count(), 1);

  coro::utils::slot_destroy(storage.value);

  EXPECT_EQ(tracked_value::destruction_count, 1);
  EXPECT_EQ(tracked_value::active_count(), 0);
}

TEST(SlotTest, SlotEmplaceWithConstructsImmovableValueInUnionStorage) {
  immovable_value::reset_counts();

  immovable_slot_storage storage{};
  int factory_call_count = 0;

  auto& value = coro::utils::slot_emplace_with(
      storage.value, [&]() noexcept -> immovable_value {
        ++factory_call_count;
        return immovable_value{9};
      });

  EXPECT_EQ(factory_call_count, 1);
  EXPECT_EQ(&value, &storage.value.get());
  EXPECT_EQ(value.value, 9);
  EXPECT_EQ(immovable_value::construction_count, 1);
  EXPECT_EQ(immovable_value::destruction_count, 0);

  coro::utils::slot_destroy(storage.value);

  EXPECT_EQ(immovable_value::destruction_count, 1);
}

TEST(SlotTest, VoidSlotEmplaceAndDestroyAreNoOps) {
  void_slot_storage storage{};

  coro::utils::slot_emplace(storage.value);
  coro::utils::slot_destroy(storage.value);
}

TEST(SlotTest, SlotEmplacePropagatesConstructorException) {
  throwing_construct::reset_counts();

  throwing_slot_storage storage{};

  EXPECT_THROW(static_cast<void>(coro::utils::slot_emplace(storage.value)),
               std::runtime_error);
  EXPECT_EQ(throwing_construct::construction_attempt_count, 1);
  EXPECT_EQ(throwing_construct::destruction_count, 0);
}

TEST(SlotTest, SlotEmplaceWithPropagatesFactoryException) {
  throwing_construct::reset_counts();

  throwing_slot_storage storage{};
  int factory_call_count = 0;

  EXPECT_THROW(static_cast<void>(coro::utils::slot_emplace_with(
                   storage.value,
                   [&]() -> throwing_construct {
                     ++factory_call_count;
                     throw std::runtime_error("factory");
                   })),
               std::runtime_error);
  EXPECT_EQ(factory_call_count, 1);
  EXPECT_EQ(throwing_construct::construction_attempt_count, 0);
  EXPECT_EQ(throwing_construct::destruction_count, 0);
}

}  // namespace
