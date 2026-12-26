/*
 * Copyright (c) 2026 Huawei Device Co., Ltd.
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include <cstdint>
#include <string>
#include <vector>

#include "napi/native_api.h"
#include "napi/native_node_api.h"

namespace {

constexpr size_t K_TIME_CASE_COUNT = 20;
constexpr size_t K_TIME_ARG_COUNT = 2;
constexpr size_t K_FIRST_CASE_NUMBER = 1;
constexpr int K_CASE_NUMBER_WIDTH = 2;
constexpr size_t K_FIRST_ARG_INDEX = 0;
constexpr size_t K_SECOND_ARG_INDEX = 1;
constexpr size_t K_THIRD_ARG_INDEX = 2;
constexpr size_t K_FOURTH_ARG_INDEX = 3;
constexpr size_t K_INDEX_STEP = 1;
constexpr int32_t K_HOURS_PER_DAY = 24;
constexpr int32_t K_MINUTES_PER_HOUR = 60;
constexpr int32_t K_SECONDS_PER_MINUTE = 60;
constexpr int32_t K_SECONDS_PER_HOUR = K_MINUTES_PER_HOUR * K_SECONDS_PER_MINUTE;
constexpr int32_t K_SECONDS_PER_DAY = K_HOURS_PER_DAY * K_SECONDS_PER_HOUR;
constexpr int32_t K_NOON_HOUR = 12;
constexpr int32_t K_NOON_SECONDS = K_NOON_HOUR * K_SECONDS_PER_HOUR;
constexpr int32_t K_MIN_CLOCK_FIELD = 0;
constexpr int32_t K_MAX_HOUR = K_HOURS_PER_DAY - K_INDEX_STEP;
constexpr int32_t K_MAX_MINUTE = K_MINUTES_PER_HOUR - K_INDEX_STEP;
constexpr int32_t K_MAX_SECOND = K_SECONDS_PER_MINUTE - K_INDEX_STEP;
constexpr int32_t K_CASE_HOUR_STEP = 5;
constexpr int32_t K_CASE_MINUTE_STEP = 7;
constexpr int32_t K_CASE_SECOND_STEP = 11;
constexpr int32_t K_MAX_TIME_DELTA = K_SECONDS_PER_DAY;
constexpr int32_t K_MINUTES_PER_DAY = K_HOURS_PER_DAY * K_MINUTES_PER_HOUR;
constexpr int32_t K_ZERO_DIFF = 0;
constexpr int K_CLOCK_FIELD_WIDTH = 2;
constexpr char K_CLOCK_SEPARATOR = ':';
constexpr char K_DAY_SUFFIX = 'd';
constexpr char K_TEXT_SPACE = ' ';
constexpr char K_DIGIT_ZERO = '0';
constexpr char K_DIGIT_NINE = '9';
constexpr int32_t K_DECIMAL_BASE = 10;
constexpr size_t K_CLOCK_FIELD_COUNT = 3;
constexpr size_t K_MAX_CLOCK_TEXT_LENGTH = 16;
constexpr size_t K_BUFFER_TERMINATOR_SIZE = 1;
constexpr size_t K_MAX_ARRAY_ITEMS = 8;
constexpr size_t K_OVERVIEW_CASE_COUNT = 10;
constexpr uint32_t K_MODULE_VERSION = 1;
constexpr uint32_t K_NO_MODULE_FLAGS = 0;

struct TimeCaseSpec {
    std::string name;
    int32_t hour;
    int32_t minute;
    int32_t second;
    int32_t totalSeconds;
};

struct TimeRelation {
    int32_t diffSeconds;
    int32_t absDiffSeconds;
    bool withinHour;
    bool crossesNoon;
};

struct ExportSpec {
    const char* name;
    napi_callback callback;
};

std::string BuildIndexedName(const char* prefix, size_t caseNumber)
{
    std::string suffix = std::to_string(caseNumber);
    if (suffix.size() < static_cast<size_t>(K_CASE_NUMBER_WIDTH)) {
        suffix.insert(
            0, static_cast<std::string::size_type>(K_CASE_NUMBER_WIDTH - suffix.size()), '0');
    }
    return std::string(prefix) + suffix;
}

size_t GetCaseIndex(void* data)
{
    return static_cast<size_t>(reinterpret_cast<uintptr_t>(data));
}

int32_t ToClockSeconds(int32_t hour, int32_t minute, int32_t second)
{
    return hour * K_SECONDS_PER_HOUR + minute * K_SECONDS_PER_MINUTE + second;
}

int32_t AbsInt32(int32_t value)
{
    return value < K_ZERO_DIFF ? -value : value;
}

int32_t FloorDivDay(int32_t value)
{
    if (value >= K_ZERO_DIFF || value % K_SECONDS_PER_DAY == K_ZERO_DIFF) {
        return value / K_SECONDS_PER_DAY;
    }
    return value / K_SECONDS_PER_DAY - K_INDEX_STEP;
}

int32_t ModuloSeconds(int32_t value)
{
    const int32_t remainder = value % K_SECONDS_PER_DAY;
    return remainder < K_ZERO_DIFF ? remainder + K_SECONDS_PER_DAY : remainder;
}

void DecomposeClock(int32_t withinDay, int32_t* hour, int32_t* minute, int32_t* second)
{
    *hour = withinDay / K_SECONDS_PER_HOUR;
    const int32_t rest = withinDay % K_SECONDS_PER_HOUR;
    *minute = rest / K_SECONDS_PER_MINUTE;
    *second = rest % K_SECONDS_PER_MINUTE;
}

TimeCaseSpec GetTimeCaseSpec(size_t caseIndex)
{
    const size_t caseNumber = caseIndex + K_FIRST_CASE_NUMBER;
    const int32_t hour = static_cast<int32_t>(caseNumber * K_CASE_HOUR_STEP) % K_HOURS_PER_DAY;
    const int32_t minute = static_cast<int32_t>(caseNumber * K_CASE_MINUTE_STEP) % K_MINUTES_PER_HOUR;
    const int32_t second = static_cast<int32_t>(caseNumber * K_CASE_SECOND_STEP) % K_SECONDS_PER_MINUTE;
    return {
        BuildIndexedName("timeCase", caseNumber),
        hour,
        minute,
        second,
        ToClockSeconds(hour, minute, second),
    };
}

void ComputeTimeRelation(const TimeCaseSpec& spec, int32_t userTotalSeconds, TimeRelation* relation)
{
    relation->diffSeconds = userTotalSeconds - spec.totalSeconds;
    relation->absDiffSeconds = AbsInt32(relation->diffSeconds);
    relation->withinHour = relation->absDiffSeconds < K_SECONDS_PER_HOUR;
    relation->crossesNoon = (spec.totalSeconds < K_NOON_SECONDS) != (userTotalSeconds < K_NOON_SECONDS);
}

const char* GetOrderingLabel(int32_t diffSeconds)
{
    if (diffSeconds == K_ZERO_DIFF) {
        return "same";
    }
    return diffSeconds < K_ZERO_DIFF ? "earlier" : "later";
}

void AppendPaddedField(std::string* output, int32_t value)
{
    std::string field = std::to_string(value);
    if (static_cast<int>(field.size()) < K_CLOCK_FIELD_WIDTH) {
        field.insert(0, static_cast<std::string::size_type>(K_CLOCK_FIELD_WIDTH - field.size()), K_DIGIT_ZERO);
    }
    if (!output->empty()) {
        output->push_back(K_CLOCK_SEPARATOR);
    }
    *output += field;
}

std::string FormatClock(int32_t hour, int32_t minute, int32_t second)
{
    std::string clock;
    AppendPaddedField(&clock, hour);
    AppendPaddedField(&clock, minute);
    AppendPaddedField(&clock, second);
    return clock;
}

std::string FormatDuration(int32_t totalSeconds)
{
    const int32_t days = totalSeconds / K_SECONDS_PER_DAY;
    const int32_t withinDay = totalSeconds % K_SECONDS_PER_DAY;
    int32_t hour = 0;
    int32_t minute = 0;
    int32_t second = 0;
    DecomposeClock(withinDay, &hour, &minute, &second);
    std::string clock;
    AppendPaddedField(&clock, hour);
    AppendPaddedField(&clock, minute);
    AppendPaddedField(&clock, second);
    std::string text;
    if (days > K_ZERO_DIFF) {
        text += std::to_string(days);
        text.push_back(K_DAY_SUFFIX);
        text.push_back(K_TEXT_SPACE);
    }
    text += clock;
    return text;
}

bool ReadInt32(napi_env env, napi_value value, const char* message, int32_t* result)
{
    napi_valuetype type = napi_undefined;
    if (napi_typeof(env, value, &type) != napi_ok) {
        return false;
    }
    if (type != napi_number) {
        napi_throw_type_error(env, nullptr, message);
        return false;
    }
    return napi_get_value_int32(env, value, result) == napi_ok;
}

bool CheckClockField(napi_env env, int32_t value, int32_t upperBound, const char* message)
{
    if (value < K_MIN_CLOCK_FIELD || value > upperBound) {
        napi_throw_range_error(env, nullptr, message);
        return false;
    }
    return true;
}

bool ReadClockText(napi_env env, napi_value value, std::string* out)
{
    napi_valuetype type = napi_undefined;
    if (napi_typeof(env, value, &type) != napi_ok || type != napi_string) {
        napi_throw_type_error(env, nullptr, "clock text must be a string");
        return false;
    }
    size_t length = 0;
    if (napi_get_value_string_utf8(env, value, nullptr, 0, &length) != napi_ok) {
        return false;
    }
    if (length > K_MAX_CLOCK_TEXT_LENGTH) {
        napi_throw_range_error(env, nullptr, "clock text is too long");
        return false;
    }
    std::vector<char> buffer(length + K_BUFFER_TERMINATOR_SIZE, '\0');
    size_t copied = 0;
    if (napi_get_value_string_utf8(env, value, buffer.data(), buffer.size(), &copied) != napi_ok) {
        return false;
    }
    out->assign(buffer.data(), copied);
    return true;
}

bool ParseNumberField(const std::string& text, size_t begin, size_t end, int32_t* out)
{
    int32_t value = 0;
    size_t digits = 0;
    for (size_t pos = begin; pos < end; pos++) {
        const char ch = text[pos];
        if (ch < K_DIGIT_ZERO || ch > K_DIGIT_NINE) {
            return false;
        }
        value = value * K_DECIMAL_BASE + static_cast<int32_t>(ch - K_DIGIT_ZERO);
        digits++;
    }
    if (digits == 0 || static_cast<int>(digits) > K_CLOCK_FIELD_WIDTH) {
        return false;
    }
    *out = value;
    return true;
}

bool ParseClockText(const std::string& text, int32_t* hour, int32_t* minute, int32_t* second)
{
    const size_t firstColon = text.find(K_CLOCK_SEPARATOR);
    if (firstColon == std::string::npos) {
        return false;
    }
    const size_t secondColon = text.find(K_CLOCK_SEPARATOR, firstColon + K_INDEX_STEP);
    if (secondColon == std::string::npos || secondColon + K_INDEX_STEP >= text.size()) {
        return false;
    }
    if (!ParseNumberField(text, 0, firstColon, hour) ||
        !ParseNumberField(text, firstColon + K_INDEX_STEP, secondColon, minute) ||
        !ParseNumberField(text, secondColon + K_INDEX_STEP, text.size(), second)) {
        return false;
    }
    return *hour <= K_MAX_HOUR && *minute <= K_MAX_MINUTE && *second <= K_MAX_SECOND;
}

bool ReadClockArgument(napi_env env, napi_value value, int32_t* hour, int32_t* minute, int32_t* second)
{
    std::string text;
    if (!ReadClockText(env, value, &text)) {
        return false;
    }
    if (!ParseClockText(text, hour, minute, second)) {
        napi_throw_error(env, "INVALID_CLOCK", "clock text must be HH:MM:SS");
        return false;
    }
    return true;
}

bool SetNamedInt32(napi_env env, napi_value object, const char* name, int32_t value)
{
    napi_value napiValue = nullptr;
    if (napi_create_int32(env, value, &napiValue) != napi_ok) {
        return false;
    }
    return napi_set_named_property(env, object, name, napiValue) == napi_ok;
}

bool SetNamedBool(napi_env env, napi_value object, const char* name, bool value)
{
    napi_value napiValue = nullptr;
    if (napi_get_boolean(env, value, &napiValue) != napi_ok) {
        return false;
    }
    return napi_set_named_property(env, object, name, napiValue) == napi_ok;
}

bool SetNamedString(napi_env env, napi_value object, const char* name, const std::string& value)
{
    napi_value napiValue = nullptr;
    if (napi_create_string_utf8(env, value.c_str(), value.size(), &napiValue) != napi_ok) {
        return false;
    }
    return napi_set_named_property(env, object, name, napiValue) == napi_ok;
}

napi_value CreateTimeResultObject(napi_env env, const TimeCaseSpec& spec,
    int32_t userHour, int32_t userMinute, const TimeRelation& relation)
{
    napi_value result = nullptr;
    NAPI_CALL(env, napi_create_object(env, &result));
    SetNamedString(env, result, "name", spec.name);
    SetNamedString(env, result, "refClock", FormatClock(spec.hour, spec.minute, spec.second));
    SetNamedString(env, result, "userClock", FormatClock(userHour, userMinute, K_MIN_CLOCK_FIELD));
    SetNamedString(env, result, "ordering", GetOrderingLabel(relation.diffSeconds));
    SetNamedInt32(env, result, "refTotalSeconds", spec.totalSeconds);
    SetNamedInt32(env, result, "diffSeconds", relation.diffSeconds);
    SetNamedInt32(env, result, "absDiffSeconds", relation.absDiffSeconds);
    SetNamedBool(env, result, "withinHour", relation.withinHour);
    SetNamedBool(env, result, "crossesNoon", relation.crossesNoon);
    return result;
}

napi_value CreateClockObject(napi_env env, int32_t hour, int32_t minute, int32_t second)
{
    napi_value result = nullptr;
    NAPI_CALL(env, napi_create_object(env, &result));
    SetNamedInt32(env, result, "hour", hour);
    SetNamedInt32(env, result, "minute", minute);
    SetNamedInt32(env, result, "second", second);
    SetNamedInt32(env, result, "totalSeconds", ToClockSeconds(hour, minute, second));
    SetNamedString(env, result, "clock", FormatClock(hour, minute, second));
    return result;
}

static napi_value RunTimeCase(napi_env env, napi_callback_info info)
{
    void* data = nullptr;
    size_t argc = K_TIME_ARG_COUNT;
    napi_value args[K_TIME_ARG_COUNT] = {nullptr};
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, args, nullptr, &data));

    const size_t caseIndex = GetCaseIndex(data);
    if (caseIndex >= K_TIME_CASE_COUNT) {
        napi_throw_error(env, nullptr, "invalid time case");
        return nullptr;
    }
    if (argc < K_TIME_ARG_COUNT) {
        napi_throw_type_error(env, nullptr, "two numbers are required");
        return nullptr;
    }

    int32_t userHour = 0;
    int32_t userMinute = 0;
    if (!ReadInt32(env, args[K_FIRST_ARG_INDEX], "hour must be a number", &userHour)) {
        return nullptr;
    }
    if (!ReadInt32(env, args[K_SECOND_ARG_INDEX], "minute must be a number", &userMinute)) {
        return nullptr;
    }
    if (!CheckClockField(env, userHour, K_MAX_HOUR, "hour must be within a day")) {
        return nullptr;
    }
    if (!CheckClockField(env, userMinute, K_MAX_MINUTE, "minute must be within an hour")) {
        return nullptr;
    }

    const auto spec = GetTimeCaseSpec(caseIndex);
    TimeRelation relation = {};
    ComputeTimeRelation(spec, ToClockSeconds(userHour, userMinute, K_MIN_CLOCK_FIELD), &relation);
    return CreateTimeResultObject(env, spec, userHour, userMinute, relation);
}

static napi_value JSParseClock(napi_env env, napi_callback_info info)
{
    size_t argc = K_INDEX_STEP;
    napi_value args[K_INDEX_STEP] = {nullptr};
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, args, nullptr, nullptr));
    if (argc < K_INDEX_STEP) {
        napi_throw_type_error(env, nullptr, "one clock text is required");
        return nullptr;
    }

    int32_t hour = 0;
    int32_t minute = 0;
    int32_t second = 0;
    if (!ReadClockArgument(env, args[K_FIRST_ARG_INDEX], &hour, &minute, &second)) {
        return nullptr;
    }
    return CreateClockObject(env, hour, minute, second);
}

static napi_value JSFormatClock(napi_env env, napi_callback_info info)
{
    size_t argc = K_CLOCK_FIELD_COUNT;
    napi_value args[K_CLOCK_FIELD_COUNT] = {nullptr};
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, args, nullptr, nullptr));
    if (argc < K_CLOCK_FIELD_COUNT) {
        napi_throw_type_error(env, nullptr, "three numbers are required");
        return nullptr;
    }

    int32_t hour = 0;
    int32_t minute = 0;
    int32_t second = 0;
    if (!ReadInt32(env, args[K_FIRST_ARG_INDEX], "hour must be a number", &hour) ||
        !ReadInt32(env, args[K_SECOND_ARG_INDEX], "minute must be a number", &minute) ||
        !ReadInt32(env, args[K_THIRD_ARG_INDEX], "second must be a number", &second)) {
        return nullptr;
    }
    if (!CheckClockField(env, hour, K_MAX_HOUR, "hour must be within a day") ||
        !CheckClockField(env, minute, K_MAX_MINUTE, "minute must be within an hour") ||
        !CheckClockField(env, second, K_MAX_SECOND, "second must be within a minute")) {
        return nullptr;
    }

    napi_value jsClock = nullptr;
    const std::string clock = FormatClock(hour, minute, second);
    NAPI_CALL(env, napi_create_string_utf8(env, clock.c_str(), clock.size(), &jsClock));
    return jsClock;
}

static napi_value JSAddSeconds(napi_env env, napi_callback_info info)
{
    size_t argc = K_CLOCK_FIELD_COUNT + K_INDEX_STEP;
    napi_value args[K_CLOCK_FIELD_COUNT + K_INDEX_STEP] = {nullptr};
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, args, nullptr, nullptr));
    if (argc < K_CLOCK_FIELD_COUNT + K_INDEX_STEP) {
        napi_throw_type_error(env, nullptr, "hour, minute, second and delta are required");
        return nullptr;
    }

    int32_t hour = 0;
    int32_t minute = 0;
    int32_t second = 0;
    int32_t delta = 0;
    if (!ReadInt32(env, args[K_FIRST_ARG_INDEX], "hour must be a number", &hour) ||
        !ReadInt32(env, args[K_SECOND_ARG_INDEX], "minute must be a number", &minute) ||
        !ReadInt32(env, args[K_THIRD_ARG_INDEX], "second must be a number", &second) ||
        !ReadInt32(env, args[K_FOURTH_ARG_INDEX], "delta must be a number", &delta)) {
        return nullptr;
    }
    if (!CheckClockField(env, hour, K_MAX_HOUR, "hour must be within a day") ||
        !CheckClockField(env, minute, K_MAX_MINUTE, "minute must be within an hour") ||
        !CheckClockField(env, second, K_MAX_SECOND, "second must be within a minute")) {
        return nullptr;
    }
    if (delta < -K_MAX_TIME_DELTA || delta > K_MAX_TIME_DELTA) {
        napi_throw_range_error(env, nullptr, "delta must be within a day");
        return nullptr;
    }

    const int32_t rawTotal = ToClockSeconds(hour, minute, second) + delta;
    int32_t newHour = 0;
    int32_t newMinute = 0;
    int32_t newSecond = 0;
    DecomposeClock(ModuloSeconds(rawTotal), &newHour, &newMinute, &newSecond);
    return CreateClockObject(env, newHour, newMinute, newSecond);
}

static napi_value JSDiffClocks(napi_env env, napi_callback_info info)
{
    size_t argc = K_TIME_ARG_COUNT;
    napi_value args[K_TIME_ARG_COUNT] = {nullptr};
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, args, nullptr, nullptr));
    if (argc < K_TIME_ARG_COUNT) {
        napi_throw_type_error(env, nullptr, "two clock texts are required");
        return nullptr;
    }

    int32_t firstHour = 0;
    int32_t firstMinute = 0;
    int32_t firstSecond = 0;
    int32_t secondHour = 0;
    int32_t secondMinute = 0;
    int32_t secondSecond = 0;
    if (!ReadClockArgument(env, args[K_FIRST_ARG_INDEX], &firstHour, &firstMinute, &firstSecond) ||
        !ReadClockArgument(env, args[K_SECOND_ARG_INDEX], &secondHour, &secondMinute, &secondSecond)) {
        return nullptr;
    }

    const int32_t diff = ToClockSeconds(secondHour, secondMinute, secondSecond) -
        ToClockSeconds(firstHour, firstMinute, firstSecond);
    napi_value result = nullptr;
    NAPI_CALL(env, napi_create_object(env, &result));
    SetNamedString(env, result, "clockA", FormatClock(firstHour, firstMinute, firstSecond));
    SetNamedString(env, result, "clockB", FormatClock(secondHour, secondMinute, secondSecond));
    SetNamedString(env, result, "ordering", GetOrderingLabel(diff));
    SetNamedInt32(env, result, "diffSeconds", diff);
    SetNamedInt32(env, result, "absDiffSeconds", AbsInt32(diff));
    SetNamedBool(env, result, "withinHour", AbsInt32(diff) < K_SECONDS_PER_HOUR);
    return result;
}

static napi_value JSSplitDuration(napi_env env, napi_callback_info info)
{
    size_t argc = K_INDEX_STEP;
    napi_value args[K_INDEX_STEP] = {nullptr};
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, args, nullptr, nullptr));
    if (argc < K_INDEX_STEP) {
        napi_throw_type_error(env, nullptr, "one number is required");
        return nullptr;
    }

    int32_t totalSeconds = 0;
    if (!ReadInt32(env, args[K_FIRST_ARG_INDEX], "totalSeconds must be a number", &totalSeconds)) {
        return nullptr;
    }
    if (totalSeconds < K_MIN_CLOCK_FIELD) {
        napi_throw_range_error(env, nullptr, "totalSeconds must not be negative");
        return nullptr;
    }

    const int32_t days = totalSeconds / K_SECONDS_PER_DAY;
    int32_t hour = 0;
    int32_t minute = 0;
    int32_t second = 0;
    DecomposeClock(totalSeconds % K_SECONDS_PER_DAY, &hour, &minute, &second);
    napi_value result = nullptr;
    NAPI_CALL(env, napi_create_object(env, &result));
    SetNamedInt32(env, result, "days", days);
    SetNamedInt32(env, result, "hours", hour);
    SetNamedInt32(env, result, "minutes", minute);
    SetNamedInt32(env, result, "seconds", second);
    SetNamedString(env, result, "duration", FormatDuration(totalSeconds));
    return result;
}

static napi_value JSApplyTimezoneOffset(napi_env env, napi_callback_info info)
{
    size_t argc = K_CLOCK_FIELD_COUNT + K_INDEX_STEP;
    napi_value args[K_CLOCK_FIELD_COUNT + K_INDEX_STEP] = {nullptr};
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, args, nullptr, nullptr));
    if (argc < K_CLOCK_FIELD_COUNT + K_INDEX_STEP) {
        napi_throw_type_error(env, nullptr, "hour, minute, second and offset are required");
        return nullptr;
    }

    int32_t hour = 0;
    int32_t minute = 0;
    int32_t second = 0;
    int32_t offsetMinutes = 0;
    if (!ReadInt32(env, args[K_FIRST_ARG_INDEX], "hour must be a number", &hour) ||
        !ReadInt32(env, args[K_SECOND_ARG_INDEX], "minute must be a number", &minute) ||
        !ReadInt32(env, args[K_THIRD_ARG_INDEX], "second must be a number", &second) ||
        !ReadInt32(env, args[K_FOURTH_ARG_INDEX], "offset must be a number", &offsetMinutes)) {
        return nullptr;
    }
    if (!CheckClockField(env, hour, K_MAX_HOUR, "hour must be within a day") ||
        !CheckClockField(env, minute, K_MAX_MINUTE, "minute must be within an hour") ||
        !CheckClockField(env, second, K_MAX_SECOND, "second must be within a minute")) {
        return nullptr;
    }
    if (offsetMinutes < -K_MINUTES_PER_DAY || offsetMinutes > K_MINUTES_PER_DAY) {
        napi_throw_range_error(env, nullptr, "offset must be within a day");
        return nullptr;
    }

    const int32_t shifted = ToClockSeconds(hour, minute, second) + offsetMinutes * K_SECONDS_PER_MINUTE;
    const int32_t dayShift = FloorDivDay(shifted);
    int32_t newHour = 0;
    int32_t newMinute = 0;
    int32_t newSecond = 0;
    DecomposeClock(ModuloSeconds(shifted), &newHour, &newMinute, &newSecond);
    napi_value result = nullptr;
    NAPI_CALL(env, napi_create_object(env, &result));
    SetNamedString(env, result, "clock", FormatClock(newHour, newMinute, newSecond));
    SetNamedInt32(env, result, "dayShift", dayShift);
    SetNamedBool(env, result, "crossedDate", dayShift != K_ZERO_DIFF);
    return result;
}

static napi_value JSClockToArray(napi_env env, napi_callback_info info)
{
    size_t argc = K_CLOCK_FIELD_COUNT;
    napi_value args[K_CLOCK_FIELD_COUNT] = {nullptr};
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, args, nullptr, nullptr));
    if (argc < K_CLOCK_FIELD_COUNT) {
        napi_throw_type_error(env, nullptr, "three numbers are required");
        return nullptr;
    }

    int32_t hour = 0;
    int32_t minute = 0;
    int32_t second = 0;
    if (!ReadInt32(env, args[K_FIRST_ARG_INDEX], "hour must be a number", &hour) ||
        !ReadInt32(env, args[K_SECOND_ARG_INDEX], "minute must be a number", &minute) ||
        !ReadInt32(env, args[K_THIRD_ARG_INDEX], "second must be a number", &second)) {
        return nullptr;
    }
    if (!CheckClockField(env, hour, K_MAX_HOUR, "hour must be within a day") ||
        !CheckClockField(env, minute, K_MAX_MINUTE, "minute must be within an hour") ||
        !CheckClockField(env, second, K_MAX_SECOND, "second must be within a minute")) {
        return nullptr;
    }

    napi_value array = nullptr;
    NAPI_CALL(env, napi_create_array_with_length(env, K_CLOCK_FIELD_COUNT, &array));
    NAPI_CALL(env, napi_set_element(env, array, K_FIRST_ARG_INDEX, args[K_FIRST_ARG_INDEX]));
    NAPI_CALL(env, napi_set_element(env, array, K_SECOND_ARG_INDEX, args[K_SECOND_ARG_INDEX]));
    NAPI_CALL(env, napi_set_element(env, array, K_THIRD_ARG_INDEX, args[K_THIRD_ARG_INDEX]));
    return array;
}

bool ReadClockArray(napi_env env, napi_value value, int32_t* out, size_t* count)
{
    bool isArray = false;
    if (napi_is_array(env, value, &isArray) != napi_ok || !isArray) {
        napi_throw_type_error(env, nullptr, "argument must be an array");
        return false;
    }
    uint32_t length = 0;
    if (napi_get_array_length(env, value, &length) != napi_ok) {
        return false;
    }
    if (length == 0 || length > static_cast<uint32_t>(K_MAX_ARRAY_ITEMS)) {
        napi_throw_range_error(env, nullptr, "array length must be within range");
        return false;
    }
    for (uint32_t index = 0; index < length; index++) {
        napi_value element = nullptr;
        if (napi_get_element(env, value, index, &element) != napi_ok) {
            return false;
        }
        if (!ReadInt32(env, element, "array element must be a number", &out[index])) {
            return false;
        }
    }
    *count = static_cast<size_t>(length);
    return true;
}

static napi_value JSSumClockArray(napi_env env, napi_callback_info info)
{
    size_t argc = K_INDEX_STEP;
    napi_value args[K_INDEX_STEP] = {nullptr};
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, args, nullptr, nullptr));
    if (argc < K_INDEX_STEP) {
        napi_throw_type_error(env, nullptr, "one array is required");
        return nullptr;
    }

    int32_t fields[K_MAX_ARRAY_ITEMS] = {K_MIN_CLOCK_FIELD};
    size_t count = 0;
    if (!ReadClockArray(env, args[K_FIRST_ARG_INDEX], fields, &count)) {
        return nullptr;
    }

    int32_t total = 0;
    for (size_t index = 0; index < count; index++) {
        if (fields[index] < K_MIN_CLOCK_FIELD || fields[index] > K_MAX_TIME_DELTA) {
            napi_throw_range_error(env, nullptr, "array element must be within a day");
            return nullptr;
        }
        total += fields[index];
    }
    napi_value result = nullptr;
    NAPI_CALL(env, napi_create_object(env, &result));
    SetNamedInt32(env, result, "count", static_cast<int32_t>(count));
    SetNamedInt32(env, result, "total", total);
    SetNamedString(env, result, "duration", FormatDuration(total));
    return result;
}

napi_value CreateOverviewItem(napi_env env, size_t caseIndex)
{
    const auto spec = GetTimeCaseSpec(caseIndex);
    TimeRelation relation = {};
    ComputeTimeRelation(spec, K_NOON_SECONDS, &relation);
    napi_value item = nullptr;
    NAPI_CALL(env, napi_create_object(env, &item));
    SetNamedString(env, item, "name", spec.name);
    SetNamedString(env, item, "clock", FormatClock(spec.hour, spec.minute, spec.second));
    SetNamedString(env, item, "ordering", GetOrderingLabel(relation.diffSeconds));
    SetNamedInt32(env, item, "totalSeconds", spec.totalSeconds);
    SetNamedBool(env, item, "withinHour", relation.withinHour);
    SetNamedBool(env, item, "crossesNoon", relation.crossesNoon);
    return item;
}

static napi_value JSRunOverview(napi_env env, napi_callback_info info)
{
    size_t argc = K_INDEX_STEP;
    napi_value args[K_INDEX_STEP] = {nullptr};
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, args, nullptr, nullptr));

    napi_value array = nullptr;
    NAPI_CALL(env, napi_create_array_with_length(env, K_OVERVIEW_CASE_COUNT, &array));
    for (size_t caseIndex = 0; caseIndex < K_OVERVIEW_CASE_COUNT; caseIndex++) {
        napi_value item = CreateOverviewItem(env, caseIndex);
        if (item == nullptr) {
            return nullptr;
        }
        NAPI_CALL(env, napi_set_element(env, array, caseIndex, item));
    }
    return array;
}

const ExportSpec K_NAMED_EXPORTS[] = {
    {"parseClock", JSParseClock},
    {"formatClock", JSFormatClock},
    {"addSeconds", JSAddSeconds},
    {"diffClocks", JSDiffClocks},
    {"splitDuration", JSSplitDuration},
    {"applyTimezoneOffset", JSApplyTimezoneOffset},
    {"clockToArray", JSClockToArray},
    {"sumClockArray", JSSumClockArray},
    {"runOverview", JSRunOverview},
};
constexpr size_t K_NAMED_EXPORT_COUNT = sizeof(K_NAMED_EXPORTS) / sizeof(K_NAMED_EXPORTS[0]);

}  // namespace

static napi_value InitTimeUtilsSuite(napi_env env, napi_value exports)
{
    std::vector<std::string> exportNames;
    std::vector<napi_property_descriptor> descriptors;
    descriptors.reserve(K_NAMED_EXPORT_COUNT + K_TIME_CASE_COUNT);
    for (size_t index = 0; index < K_NAMED_EXPORT_COUNT; index++) {
        descriptors.push_back(napi_property_descriptor{
            K_NAMED_EXPORTS[index].name,
            nullptr,
            K_NAMED_EXPORTS[index].callback,
            nullptr,
            nullptr,
            nullptr,
            napi_default,
            nullptr,
        });
    }
    exportNames.reserve(K_TIME_CASE_COUNT);
    for (size_t caseIndex = 0; caseIndex < K_TIME_CASE_COUNT; caseIndex++) {
        exportNames.emplace_back(
            BuildIndexedName("testTimeCase", caseIndex + K_FIRST_CASE_NUMBER));
        descriptors.push_back(napi_property_descriptor{
            exportNames.back().c_str(),
            nullptr,
            RunTimeCase,
            nullptr,
            nullptr,
            nullptr,
            napi_default,
            reinterpret_cast<void*>(static_cast<uintptr_t>(caseIndex)),
        });
    }
    NAPI_CALL(env, napi_define_properties(env, exports, descriptors.size(), descriptors.data()));
    return exports;
}

static napi_module g_timeUtilsSuiteModule = {
    .nm_version = K_MODULE_VERSION,
    .nm_flags = K_NO_MODULE_FLAGS,
    .nm_filename = nullptr,
    .nm_register_func = InitTimeUtilsSuite,
    .nm_modname = "time_utils_suite",
    .nm_priv = nullptr,
};

extern "C" __attribute__((constructor)) void RegisterTimeUtilsSuiteModule(void)
{
    napi_module_register(&g_timeUtilsSuiteModule);
}
