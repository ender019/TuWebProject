#include <sstream>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include "core/logger.hpp"

namespace {

    struct ObservedValue {
        int* insertions;
    };

    std::ostream& operator<<(std::ostream& out, const ObservedValue& value) {
        ++*value.insertions;
        return out << "value";
    }

    class TestLogger final: public TuWeb::Core::ITLogger {
    private:
        TuWeb::Core::LogLevel _level;
        std::string _message;

    protected:
        void log(TuWeb::Core::LogLevel, std::string_view message) noexcept override {
            _message = message;
        }

    public:
        explicit TestLogger(TuWeb::Core::LogLevel level) noexcept
            : _level(level)
        {}

        bool enabled(TuWeb::Core::LogLevel level) const noexcept override {
            return level >= _level;
        }

        const std::string& message() const noexcept {
            return _message;
        }
    };

}

TEST(LoggerTest, DoesNotFormatDisabledMessage) {
    TestLogger logger(TuWeb::Core::LogLevel::Info);
    int insertions = 0;

    logger.trace("{}", ObservedValue{&insertions});

    EXPECT_EQ(insertions, 0);
    EXPECT_TRUE(logger.message().empty());
}

TEST(LoggerTest, FormatsEnabledMessage) {
    TestLogger logger(TuWeb::Core::LogLevel::Info);
    int insertions = 0;

    logger.info("result: {}", ObservedValue{&insertions});

    EXPECT_EQ(insertions, 1);
    EXPECT_EQ(logger.message(), "result: value");
}

TEST(LoggerTest, ReportsEnabledLevels) {
    TestLogger logger(TuWeb::Core::LogLevel::Warn);

    EXPECT_FALSE(logger.enabled(TuWeb::Core::LogLevel::Info));
    EXPECT_TRUE(logger.enabled(TuWeb::Core::LogLevel::Warn));
    EXPECT_TRUE(logger.enabled(TuWeb::Core::LogLevel::Error));
}
