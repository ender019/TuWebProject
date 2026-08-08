#include "utils/ring_buffer.hpp"

#include <gtest/gtest.h>

#include <array>
#include <string>

TEST(RingBuffer, StartsEmpty) {
    TuWeb::Utils::RingBuffer buffer(8);

    EXPECT_TRUE(buffer.empty());
    EXPECT_EQ(buffer.size(), 0U);
    EXPECT_TRUE(buffer.get().empty());
}

TEST(RingBuffer, PreservesWrittenBytes) {
    TuWeb::Utils::RingBuffer buffer(8);
    const std::string data = "abcdef";

    buffer.push(data.data(), data.size());

    EXPECT_FALSE(buffer.empty());
    EXPECT_EQ(buffer.size(), data.size());
    EXPECT_EQ(buffer.get(), data);
    EXPECT_EQ(buffer.get(3), "abc");
    EXPECT_EQ(buffer.size(), data.size());
}

TEST(RingBuffer, PreservesOrderAfterWrapAround) {
    TuWeb::Utils::RingBuffer buffer(8);
    const std::string first = "abcdef";
    const std::string second = "ghijkl";

    buffer.push(first.data(), first.size());
    ASSERT_EQ(buffer.pop(4), 1);
    buffer.push(second.data(), second.size());

    EXPECT_EQ(buffer.size(), 8U);
    EXPECT_EQ(buffer.get(), "efghijkl");
}

TEST(RingBuffer, ExpandsWrappedBufferWithoutChangingOrder) {
    TuWeb::Utils::RingBuffer buffer(8);
    const std::string first = "abcdef";
    const std::string wrapped = "ghijkl";
    const std::string overflow = "mnop";

    buffer.push(first.data(), first.size());
    ASSERT_EQ(buffer.pop(4), 1);
    buffer.push(wrapped.data(), wrapped.size());
    buffer.push(overflow.data(), overflow.size());

    EXPECT_EQ(buffer.size(), 12U);
    EXPECT_EQ(buffer.get(), "efghijklmnop");
}

TEST(RingBuffer, CopyDoesNotConsumeBytes) {
    TuWeb::Utils::RingBuffer buffer(4);
    const std::string data = "data";
    std::array<char, 8> destination{};

    buffer.push(data.data(), data.size());
    const std::size_t copied = buffer.copy(destination.data(), destination.size());

    EXPECT_EQ(copied, data.size());
    EXPECT_EQ(std::string(destination.data(), copied), data);
    EXPECT_EQ(buffer.size(), data.size());
    EXPECT_EQ(buffer.get(), data);
}

TEST(RingBuffer, RejectsPopLargerThanStoredData) {
    TuWeb::Utils::RingBuffer buffer(4);
    const std::string data = "abc";
    buffer.push(data.data(), data.size());

    EXPECT_EQ(buffer.pop(4), 0);
    EXPECT_EQ(buffer.size(), data.size());
    EXPECT_EQ(buffer.get(), data);
}

TEST(RingBuffer, PopAllBytesResetsBufferForReuse) {
    TuWeb::Utils::RingBuffer buffer(4);
    const std::string first = "abcd";
    const std::string second = "xy";

    buffer.push(first.data(), first.size());
    ASSERT_EQ(buffer.pop(first.size()), 1);

    EXPECT_TRUE(buffer.empty());
    EXPECT_EQ(buffer.size(), 0U);

    buffer.push(second.data(), second.size());
    EXPECT_EQ(buffer.get(), second);
}

TEST(RingBuffer, ClearRemovesWrappedData) {
    TuWeb::Utils::RingBuffer buffer(4);
    const std::string first = "abcd";
    const std::string wrapped = "ef";

    buffer.push(first.data(), first.size());
    ASSERT_EQ(buffer.pop(3), 1);
    buffer.push(wrapped.data(), wrapped.size());
    buffer.clear();

    EXPECT_TRUE(buffer.empty());
    EXPECT_EQ(buffer.size(), 0U);
    EXPECT_TRUE(buffer.get().empty());
}

TEST(RingBuffer, PreservesBinaryData) {
    TuWeb::Utils::RingBuffer buffer(2);
    const std::string binary("a\0b\0c", 5);

    buffer.push(binary.data(), binary.size());

    EXPECT_EQ(buffer.size(), binary.size());
    EXPECT_EQ(buffer.get(), binary);
}

TEST(RingBuffer, SupportsZeroInitialCapacity) {
    TuWeb::Utils::RingBuffer buffer(0);
    const std::string data = "x";

    buffer.push(data.data(), data.size());

    EXPECT_EQ(buffer.size(), 1U);
    EXPECT_EQ(buffer.get(), data);
}
