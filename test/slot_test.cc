#include "coro/utils/slot.h"

#include <gtest/gtest.h>

#include <stdexcept>
#include <type_traits>
#include <utility>

namespace {

struct DefaultSlotFlavor {
  static constexpr bool aligned = false;
};

struct AlignedSlotFlavor {
  static constexpr bool aligned = true;
};

template <typename T, typename Flavor>
using slot_t = coro::utils::slot<T, Flavor::aligned>;

template <typename T>
using default_slot_t = slot_t<T, DefaultSlotFlavor>;

template <typename T>
using aligned_slot_t = slot_t<T, AlignedSlotFlavor>;

template <typename Flavor>
class SlotContractTest : public testing::Test {};

using SlotFlavors = testing::Types<DefaultSlotFlavor, AlignedSlotFlavor>;
TYPED_TEST_SUITE(SlotContractTest, SlotFlavors);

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

struct lvalue_only_factory {
  int call_count = 0;

  lvalue_only_factory() = default;
  lvalue_only_factory(const lvalue_only_factory&) = delete;
  lvalue_only_factory(lvalue_only_factory&&) = delete;

  tracked_value operator()() & noexcept {
    ++call_count;
    return tracked_value{42};
  }
  tracked_value operator()() && = delete;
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

template <typename Flavor>
union tracked_slot_storage {
  slot_t<tracked_value, Flavor> value;

  tracked_slot_storage() noexcept {}
  ~tracked_slot_storage() noexcept {}
};

template <typename Flavor>
union immovable_slot_storage {
  slot_t<immovable_value, Flavor> value;

  immovable_slot_storage() noexcept {}
  ~immovable_slot_storage() noexcept {}
};

template <typename Flavor>
union throwing_slot_storage {
  slot_t<throwing_construct, Flavor> value;

  throwing_slot_storage() noexcept {}
  ~throwing_slot_storage() noexcept {}
};

template <typename Flavor>
union void_slot_storage {
  slot_t<void, Flavor> value;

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

struct throwing_ref_conversion {
  operator int&() noexcept(false);
};

struct unconstructible_argument {};

struct wrong_factory {
  long operator()() const noexcept { return 42; }
};

template <typename Slot, typename... Args>
concept can_construct = requires(Slot& slot, Args&&... args) {
  slot.construct(std::forward<Args>(args)...);
};

template <typename Slot, typename... Args>
concept can_emplace = requires(Slot& slot, Args&&... args) {
  coro::utils::slot_emplace(slot, std::forward<Args>(args)...);
};

template <typename Slot, typename Func>
concept can_construct_with = requires(Slot& slot, Func&& func) {
  slot.construct_with(std::forward<Func>(func));
};

template <typename Slot, typename Func>
concept can_emplace_with = requires(Slot& slot, Func&& func) {
  coro::utils::slot_emplace_with(slot, std::forward<Func>(func));
};

static_assert(!std::is_copy_constructible_v<default_slot_t<int>>);
static_assert(!std::is_copy_assignable_v<default_slot_t<int>>);
static_assert(!std::is_move_constructible_v<default_slot_t<int>>);
static_assert(!std::is_move_assignable_v<default_slot_t<int>>);
static_assert(!std::is_copy_constructible_v<aligned_slot_t<int>>);
static_assert(!std::is_copy_assignable_v<aligned_slot_t<int>>);
static_assert(!std::is_move_constructible_v<aligned_slot_t<int>>);
static_assert(!std::is_move_assignable_v<aligned_slot_t<int>>);

static_assert(can_construct<default_slot_t<int>, int>);
static_assert(!can_construct<default_slot_t<int>, unconstructible_argument>);
static_assert(can_construct<aligned_slot_t<int>, int>);
static_assert(!can_construct<aligned_slot_t<int>, unconstructible_argument>);
static_assert(can_construct<default_slot_t<const long&>, long&>);
static_assert(can_construct<default_slot_t<const long&>, const long&>);
static_assert(can_construct<aligned_slot_t<const long&>, long&>);
static_assert(can_construct<default_slot_t<int&&>, int&&>);
static_assert(!can_construct<default_slot_t<const long&>, int>);
static_assert(!can_construct<default_slot_t<const long&>, int&>);
static_assert(!can_construct<default_slot_t<const long&>, int&&>);
static_assert(!can_construct<aligned_slot_t<const long&>, int&>);
static_assert(!can_construct<aligned_slot_t<const long&>, int>);
static_assert(!can_emplace<default_slot_t<const long&>, int&>);
static_assert(!can_emplace<aligned_slot_t<const long&>, int&>);
static_assert(can_emplace<default_slot_t<const long&>, long&>);
static_assert(can_emplace<default_slot_t<int>, int>);
static_assert(!can_emplace<default_slot_t<int>, unconstructible_argument>);
static_assert(can_emplace<aligned_slot_t<int>, int>);
static_assert(!can_emplace<aligned_slot_t<int>, unconstructible_argument>);
static_assert(can_construct_with<default_slot_t<int>, decltype(&make_int)>);
static_assert(!can_construct_with<default_slot_t<int>, wrong_factory>);
static_assert(can_construct_with<aligned_slot_t<int>, decltype(&make_int)>);
static_assert(!can_construct_with<aligned_slot_t<int>, wrong_factory>);
static_assert(can_emplace_with<default_slot_t<int>, decltype(&make_int)>);
static_assert(!can_emplace_with<default_slot_t<int>, wrong_factory>);
static_assert(can_emplace_with<aligned_slot_t<int>, decltype(&make_int)>);
static_assert(!can_emplace_with<aligned_slot_t<int>, wrong_factory>);

static_assert(
    std::is_same_v<
        decltype(std::declval<default_slot_t<ref_qualifier_probe>&>().get()),
        ref_qualifier_probe&>);
static_assert(
    std::is_same_v<
        decltype(std::declval<default_slot_t<ref_qualifier_probe>&&>().get()),
        ref_qualifier_probe&&>);
static_assert(
    std::is_same_v<
        decltype(std::declval<const default_slot_t<ref_qualifier_probe>&>()
                     .get()),
        const ref_qualifier_probe&>);
static_assert(
    std::is_same_v<
        decltype(std::declval<const default_slot_t<ref_qualifier_probe>&&>()
                     .get()),
        const ref_qualifier_probe&&>);
static_assert(std::is_same_v<decltype(std::declval<default_slot_t<int>&>()
                                          .construct_with(&make_int)),
                             int&>);
static_assert(std::is_same_v<decltype(std::declval<default_slot_t<int&>&>()
                                          .construct_with(&make_int_lvalue)),
                             int&>);
static_assert(std::is_same_v<decltype(std::declval<default_slot_t<int&&>&>()
                                          .construct_with(&make_int_rvalue)),
                             int&&>);
static_assert(std::is_same_v<decltype(std::declval<default_slot_t<void>&>()
                                          .construct_with(&make_void)),
                             void>);
static_assert(noexcept(std::declval<default_slot_t<int>&>().construct(1)));
static_assert(!noexcept(
    std::declval<default_slot_t<throwing_default_construct>&>().construct()));
static_assert(noexcept(std::declval<default_slot_t<long&>&>().construct(
    std::declval<long&>())));
static_assert(!noexcept(std::declval<default_slot_t<int&>&>().construct(
    std::declval<throwing_ref_conversion&>())));
static_assert(
    noexcept(std::declval<default_slot_t<int>&>().construct_with(&make_int)));
static_assert(!noexcept(
    std::declval<default_slot_t<int>&>().construct_with(&make_int_throwing)));
static_assert(
    std::is_same_v<
        decltype(std::declval<aligned_slot_t<ref_qualifier_probe>&>().get()),
        decltype(std::declval<default_slot_t<ref_qualifier_probe>&>().get())>);
static_assert(std::is_same_v<decltype(std::declval<aligned_slot_t<int>&>()
                                          .construct_with(&make_int)),
                             decltype(std::declval<default_slot_t<int>&>()
                                          .construct_with(&make_int))>);

TYPED_TEST(SlotContractTest, ValueConstructGetAndDestruct) {
  tracked_value::reset_counts();

  slot_t<tracked_value, TypeParam> slot;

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

TYPED_TEST(SlotContractTest, ValueConstructWithUsesCopyElision) {
  immovable_value::reset_counts();

  slot_t<immovable_value, TypeParam> slot;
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

TYPED_TEST(SlotContractTest, LvalueReferenceSlotAliasesOriginalObject) {
  int first = 11;
  int second = 29;

  slot_t<int&, TypeParam> slot;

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

TYPED_TEST(SlotContractTest, RvalueReferenceSlotAliasesOriginalObject) {
  int first = 13;
  int second = 31;

  slot_t<int&&, TypeParam> slot;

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

TYPED_TEST(SlotContractTest, VoidAndConstVoidSlotsAreUsable) {
  slot_t<void, TypeParam> void_slot;
  bool void_callback_called = false;

  void_slot.construct();
  void_slot.construct_with([&]() noexcept { void_callback_called = true; });
  void_slot.get();
  void_slot.destruct();

  EXPECT_TRUE(void_callback_called);

  slot_t<const void, TypeParam> const_void_slot;
  bool const_void_callback_called = false;

  const_void_slot.construct();
  const_void_slot.construct_with(
      [&]() noexcept { const_void_callback_called = true; });
  const_void_slot.get();
  const_void_slot.destruct();

  EXPECT_TRUE(const_void_callback_called);
}

TYPED_TEST(SlotContractTest,
           SlotEmplaceAndDestroyManageLifetimeInUnionStorage) {
  tracked_value::reset_counts();

  tracked_slot_storage<TypeParam> storage{};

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

TYPED_TEST(SlotContractTest,
           SlotEmplaceWithConstructsImmovableValueInUnionStorage) {
  immovable_value::reset_counts();

  immovable_slot_storage<TypeParam> storage{};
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

TYPED_TEST(SlotContractTest, SlotEmplaceWithAcceptsNoncopyableLvalueFactory) {
  tracked_value::reset_counts();

  tracked_slot_storage<TypeParam> storage{};
  lvalue_only_factory factory;

  auto& value = coro::utils::slot_emplace_with(storage.value, factory);

  EXPECT_EQ(factory.call_count, 1);
  EXPECT_EQ(value.value, 42);
  EXPECT_EQ(tracked_value::value_construction_count, 1);
  EXPECT_EQ(tracked_value::destruction_count, 0);

  coro::utils::slot_destroy(storage.value);

  EXPECT_EQ(tracked_value::destruction_count, 1);
}

TYPED_TEST(SlotContractTest, VoidSlotEmplaceAndDestroyAreNoOps) {
  void_slot_storage<TypeParam> storage{};

  coro::utils::slot_emplace(storage.value);
  coro::utils::slot_destroy(storage.value);
}

TYPED_TEST(SlotContractTest, SlotEmplacePropagatesConstructorException) {
  throwing_construct::reset_counts();

  throwing_slot_storage<TypeParam> storage{};

  EXPECT_THROW(static_cast<void>(coro::utils::slot_emplace(storage.value)),
               std::runtime_error);
  EXPECT_EQ(throwing_construct::construction_attempt_count, 1);
  EXPECT_EQ(throwing_construct::destruction_count, 0);
}

TYPED_TEST(SlotContractTest, SlotEmplaceWithPropagatesFactoryException) {
  throwing_construct::reset_counts();

  throwing_slot_storage<TypeParam> storage{};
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
