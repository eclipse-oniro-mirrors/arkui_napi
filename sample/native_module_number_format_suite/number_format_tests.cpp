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

constexpr size_t K_NUMBER_CASE_COUNT = 20;
constexpr size_t K_FIRST_CASE_NUMBER = 1;
constexpr int K_CASE_NUMBER_WIDTH = 2;
constexpr size_t K_FIRST_ARG_INDEX = 0;
constexpr size_t K_SECOND_ARG_INDEX = 1;
constexpr size_t K_INDEX_STEP = 1;
constexpr size_t K_OVERVIEW_COUNT = 10;
constexpr size_t K_MAX_TEXT_LENGTH = 32;
constexpr size_t K_BUFFER_TERMINATOR_SIZE = 1;
constexpr int32_t K_ZERO_DIFF = 0;
constexpr int32_t K_ONE_VALUE = 1;
constexpr int32_t K_MIN_INPUT = 1;
constexpr int32_t K_MAX_SAFE_INPUT = 1000000000;
constexpr int32_t K_MAX_ROMAN = 3999;
constexpr int32_t K_MIN_BASE = 2;
constexpr int32_t K_MAX_BASE = 36;
constexpr int32_t K_DECIMAL_BASE = 10;
constexpr int32_t K_MAX_DIGIT = 9;
constexpr int32_t K_LETTER_VALUE_OFFSET = 10;
constexpr int32_t K_MODULO_TEN = 10;
constexpr int32_t K_MODULO_HUNDRED = 100;
constexpr int32_t K_GROUP_MODULO = 1000;
constexpr int32_t K_GROUP_SIZE = 3;
constexpr int32_t K_TEEN_THRESHOLD = 10;
constexpr int32_t K_TEEN_LIMIT = 13;
constexpr int32_t K_ORDINAL_TH = 0;
constexpr int32_t K_ORDINAL_ST = 1;
constexpr int32_t K_ORDINAL_ND = 2;
constexpr int32_t K_ORDINAL_RD = 3;
constexpr int32_t K_CASE_BASE_STEP = 137;
constexpr int32_t K_CASE_VALUE_CYCLE = 9000;
constexpr int32_t K_ROUND_STEP_BASE = 50;
constexpr int32_t K_STEP_CYCLE = 9;
constexpr int32_t K_MIN_ROUND_STEP = 1;
constexpr int32_t K_MAX_ROUND_STEP = 1000000;
constexpr char K_DIGIT_ZERO = '0';
constexpr char K_DIGIT_NINE = '9';
constexpr char K_LETTER_A = 'a';
constexpr char K_LETTER_Z = 'z';
constexpr char K_MINUS_SIGN = '-';
constexpr char K_GROUP_SEPARATOR = ',';
constexpr uint32_t K_MODULE_VERSION = 1;
constexpr uint32_t K_NO_MODULE_FLAGS = 0;

constexpr int32_t K_ROMAN_VALUES[] = {1000, 900, 500, 400, 100, 90, 50, 40, 10, 9, 5, 4, 1};
constexpr const char* K_ROMAN_SYMBOLS[] = {
    "M", "CM", "D", "CD", "C", "XC", "L", "XL", "X", "IX", "V", "IV", "I"};
constexpr size_t K_ROMAN_TABLE_SIZE = sizeof(K_ROMAN_VALUES) / sizeof(K_ROMAN_VALUES[0]);
constexpr char K_ROMAN_LETTERS[] = {'M', 'D', 'C', 'L', 'X', 'V', 'I'};
constexpr int32_t K_ROMAN_LETTER_VALUES[] = {1000, 500, 100, 50, 10, 5, 1};
constexpr size_t K_ROMAN_LETTER_COUNT = sizeof(K_ROMAN_LETTERS) / sizeof(K_ROMAN_LETTERS[0]);
constexpr int32_t K_DOUBLE_VALUE = 2;
constexpr const char* K_ORDINAL_SUFFIXES[] = {"th", "st", "nd", "rd"};

struct NumberCaseSpec {
    std::string name;
    int32_t base;
    int32_t step;
};

struct NumberRelation {
    int32_t diff;
    int32_t absDiff;
    bool withinStep;
    bool crossesThousand;
    bool sameGroupRemainder;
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
            0, static_cast<std::string::size_type>(K_CASE_NUMBER_WIDTH - suffix.size()), K_DIGIT_ZERO);
    }
    return std::string(prefix) + suffix;
}

size_t GetCaseIndex(void* data)
{
    return static_cast<size_t>(reinterpret_cast<uintptr_t>(data));
}

int32_t AbsInt32(int32_t value)
{
    return value < K_ZERO_DIFF ? -value : value;
}

NumberCaseSpec GetNumberCaseSpec(size_t caseIndex)
{
    const size_t caseNumber = caseIndex + K_FIRST_CASE_NUMBER;
    const int32_t base = static_cast<int32_t>(caseNumber * K_CASE_BASE_STEP) % K_CASE_VALUE_CYCLE + K_MIN_INPUT;
    const int32_t step = K_ROUND_STEP_BASE +
        static_cast<int32_t>(caseNumber % static_cast<size_t>(K_STEP_CYCLE)) * K_ROUND_STEP_BASE;
    return {BuildIndexedName("numberCase", caseNumber), base, step};
}

void ComputeNumberRelation(const NumberCaseSpec& spec, int32_t userValue, NumberRelation* relation)
{
    relation->diff = userValue - spec.base;
    relation->absDiff = AbsInt32(relation->diff);
    relation->withinStep = relation->absDiff < spec.step;
    relation->crossesThousand = userValue / K_GROUP_MODULO != spec.base / K_GROUP_MODULO;
    relation->sameGroupRemainder = userValue % K_GROUP_MODULO == spec.base % K_GROUP_MODULO;
}

const char* GetOrderingLabel(int32_t diff)
{
    if (diff == K_ZERO_DIFF) {
        return "same";
    }
    return diff < K_ZERO_DIFF ? "smaller" : "larger";
}

const char* OrdinalSuffix(int32_t value)
{
    const int32_t absValue = AbsInt32(value);
    const int32_t teens = absValue % K_MODULO_HUNDRED;
    if (teens >= K_TEEN_THRESHOLD && teens <= K_TEEN_LIMIT) {
        return K_ORDINAL_SUFFIXES[K_ORDINAL_TH];
    }
    const int32_t tens = absValue % K_MODULO_TEN;
    if (tens == K_ORDINAL_ST || tens == K_ORDINAL_ND || tens == K_ORDINAL_RD) {
        return K_ORDINAL_SUFFIXES[tens];
    }
    return K_ORDINAL_SUFFIXES[K_ORDINAL_TH];
}

std::string ToRoman(int32_t value)
{
    std::string roman;
    int32_t rest = value;
    for (size_t index = 0; index < K_ROMAN_TABLE_SIZE; index++) {
        while (rest >= K_ROMAN_VALUES[index]) {
            roman += K_ROMAN_SYMBOLS[index];
            rest -= K_ROMAN_VALUES[index];
        }
    }
    return roman;
}

bool RomanSymbolValue(char symbol, int32_t* out)
{
    for (size_t index = 0; index < K_ROMAN_LETTER_COUNT; index++) {
        if (K_ROMAN_LETTERS[index] == symbol) {
            *out = K_ROMAN_LETTER_VALUES[index];
            return true;
        }
    }
    return false;
}

bool FromRoman(const std::string& text, int32_t* out)
{
    if (text.empty() || text.size() > K_MAX_TEXT_LENGTH) {
        return false;
    }
    int32_t value = 0;
    int32_t previous = 0;
    for (size_t pos = 0; pos < text.size(); pos++) {
        int32_t current = 0;
        if (!RomanSymbolValue(text[pos], &current)) {
            return false;
        }
        if (current > previous) {
            value += current - K_DOUBLE_VALUE * previous;
        } else {
            value += current;
        }
        previous = current;
    }
    if (value < K_MIN_INPUT || value > K_MAX_ROMAN || ToRoman(value) != text) {
        return false;
    }
    *out = value;
    return true;
}

char DigitToChar(int32_t digit)
{
    if (digit < K_LETTER_VALUE_OFFSET) {
        return static_cast<char>(K_DIGIT_ZERO + digit);
    }
    return static_cast<char>(K_LETTER_A + digit - K_LETTER_VALUE_OFFSET);
}

bool CharToDigit(char ch, int32_t base, int32_t* out)
{
    int32_t digit = 0;
    if (ch >= K_DIGIT_ZERO && ch <= K_DIGIT_NINE) {
        digit = ch - K_DIGIT_ZERO;
    } else if (ch >= K_LETTER_A && ch <= K_LETTER_Z) {
        digit = ch - K_LETTER_A + K_LETTER_VALUE_OFFSET;
    } else {
        return false;
    }
    if (digit >= base) {
        return false;
    }
    *out = digit;
    return true;
}

std::string ToBaseString(int32_t value, int32_t base)
{
    if (value == K_ZERO_DIFF) {
        return std::string(1, K_DIGIT_ZERO);
    }
    const int32_t safeBase = base >= K_MIN_BASE ? base : K_MIN_BASE;
    const bool negative = value < K_ZERO_DIFF;
    int32_t rest = AbsInt32(value);
    std::string digits;
    while (rest > K_ZERO_DIFF) {
        digits.push_back(DigitToChar(rest % safeBase));
        rest /= safeBase;
    }
    std::string text;
    if (negative) {
        text.push_back(K_MINUS_SIGN);
    }
    text.append(digits.rbegin(), digits.rend());
    return text;
}

bool FromBaseString(const std::string& text, int32_t base, int32_t* out)
{
    if (text.empty() || text.size() > K_MAX_TEXT_LENGTH) {
        return false;
    }
    size_t pos = 0;
    bool negative = false;
    if (text[pos] == K_MINUS_SIGN) {
        negative = true;
        pos++;
    }
    if (pos >= text.size()) {
        return false;
    }
    int32_t value = 0;
    const int32_t safeBase = base >= K_MIN_BASE ? base : K_MIN_BASE;
    for (; pos < text.size(); pos++) {
        int32_t digit = 0;
        if (!CharToDigit(text[pos], base, &digit)) {
            return false;
        }
        if (value > (K_MAX_SAFE_INPUT - digit) / safeBase) {
            return false;
        }
        value = value * safeBase + digit;
    }
    *out = negative ? -value : value;
    return true;
}

std::string FormatThousands(int32_t value)
{
    const bool negative = value < K_ZERO_DIFF;
    const std::string digits = std::to_string(AbsInt32(value));
    std::string grouped;
    for (size_t pos = 0; pos < digits.size(); pos++) {
        if (pos > 0 && (digits.size() - pos) % K_GROUP_SIZE == 0) {
            grouped.push_back(K_GROUP_SEPARATOR);
        }
        grouped.push_back(digits[pos]);
    }
    if (negative) {
        grouped.insert(0, 1, K_MINUS_SIGN);
    }
    return grouped;
}

int32_t ReverseDigits(int32_t value)
{
    const bool negative = value < K_ZERO_DIFF;
    int32_t rest = AbsInt32(value);
    int32_t reversed = 0;
    while (rest > K_ZERO_DIFF) {
        reversed = reversed * K_DECIMAL_BASE + rest % K_DECIMAL_BASE;
        rest /= K_DECIMAL_BASE;
    }
    return negative ? -reversed : reversed;
}

void ComputeDigitStats(int32_t value, int32_t* sum, int32_t* count, int32_t* maxDigit, int32_t* minDigit)
{
    *sum = 0;
    *count = 0;
    *maxDigit = 0;
    *minDigit = K_MAX_DIGIT;
    int32_t rest = AbsInt32(value);
    if (rest == K_ZERO_DIFF) {
        *count = K_ONE_VALUE;
        *minDigit = K_ZERO_DIFF;
        return;
    }
    while (rest > K_ZERO_DIFF) {
        const int32_t digit = rest % K_DECIMAL_BASE;
        *sum += digit;
        *count += K_INDEX_STEP;
        if (digit > *maxDigit) {
            *maxDigit = digit;
        }
        if (digit < *minDigit) {
            *minDigit = digit;
        }
        rest /= K_DECIMAL_BASE;
    }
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

bool CheckSafeInput(napi_env env, int32_t value, const char* message)
{
    if (value < -K_MAX_SAFE_INPUT || value > K_MAX_SAFE_INPUT) {
        napi_throw_range_error(env, nullptr, message);
        return false;
    }
    return true;
}

bool ReadText(napi_env env, napi_value value, std::string* out)
{
    napi_valuetype type = napi_undefined;
    if (napi_typeof(env, value, &type) != napi_ok || type != napi_string) {
        napi_throw_type_error(env, nullptr, "argument must be a string");
        return false;
    }
    size_t length = 0;
    if (napi_get_value_string_utf8(env, value, nullptr, 0, &length) != napi_ok) {
        return false;
    }
    if (length > K_MAX_TEXT_LENGTH) {
        napi_throw_range_error(env, nullptr, "text is too long");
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

napi_value CreateTextResult(napi_env env, const std::string& text)
{
    napi_value jsText = nullptr;
    NAPI_CALL(env, napi_create_string_utf8(env, text.c_str(), text.size(), &jsText));
    return jsText;
}

static napi_value RunNumberCase(napi_env env, napi_callback_info info)
{
    void* data = nullptr;
    size_t argc = K_INDEX_STEP;
    napi_value args[K_INDEX_STEP] = {nullptr};
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, args, nullptr, &data));

    const size_t caseIndex = GetCaseIndex(data);
    if (caseIndex >= K_NUMBER_CASE_COUNT) {
        napi_throw_error(env, nullptr, "invalid number case");
        return nullptr;
    }
    if (argc < K_INDEX_STEP) {
        napi_throw_type_error(env, nullptr, "one number is required");
        return nullptr;
    }

    int32_t userValue = 0;
    if (!ReadInt32(env, args[K_FIRST_ARG_INDEX], "value must be a number", &userValue)) {
        return nullptr;
    }
    if (!CheckSafeInput(env, userValue, "value must be within safe range")) {
        return nullptr;
    }

    const auto spec = GetNumberCaseSpec(caseIndex);
    NumberRelation relation = {};
    ComputeNumberRelation(spec, userValue, &relation);
    napi_value result = nullptr;
    NAPI_CALL(env, napi_create_object(env, &result));
    SetNamedString(env, result, "name", spec.name);
    SetNamedInt32(env, result, "base", spec.base);
    SetNamedInt32(env, result, "step", spec.step);
    SetNamedInt32(env, result, "diff", relation.diff);
    SetNamedInt32(env, result, "absDiff", relation.absDiff);
    SetNamedString(env, result, "ordering", GetOrderingLabel(relation.diff));
    SetNamedBool(env, result, "withinStep", relation.withinStep);
    SetNamedBool(env, result, "crossesThousand", relation.crossesThousand);
    SetNamedBool(env, result, "sameGroupRemainder", relation.sameGroupRemainder);
    SetNamedString(env, result, "thousands", FormatThousands(userValue));
    return result;
}

static napi_value JSToRoman(napi_env env, napi_callback_info info)
{
    size_t argc = K_INDEX_STEP;
    napi_value args[K_INDEX_STEP] = {nullptr};
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, args, nullptr, nullptr));
    if (argc < K_INDEX_STEP) {
        napi_throw_type_error(env, nullptr, "one number is required");
        return nullptr;
    }

    int32_t value = 0;
    if (!ReadInt32(env, args[K_FIRST_ARG_INDEX], "value must be a number", &value)) {
        return nullptr;
    }
    if (value < K_MIN_INPUT || value > K_MAX_ROMAN) {
        napi_throw_range_error(env, nullptr, "value must be within roman range");
        return nullptr;
    }
    return CreateTextResult(env, ToRoman(value));
}

static napi_value JSFromRoman(napi_env env, napi_callback_info info)
{
    size_t argc = K_INDEX_STEP;
    napi_value args[K_INDEX_STEP] = {nullptr};
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, args, nullptr, nullptr));
    if (argc < K_INDEX_STEP) {
        napi_throw_type_error(env, nullptr, "one roman text is required");
        return nullptr;
    }

    std::string text;
    if (!ReadText(env, args[K_FIRST_ARG_INDEX], &text)) {
        return nullptr;
    }
    int32_t value = 0;
    if (!FromRoman(text, &value)) {
        napi_throw_error(env, "INVALID_ROMAN", "roman text must be within MCMXCIX range");
        return nullptr;
    }
    napi_value jsValue = nullptr;
    NAPI_CALL(env, napi_create_int32(env, value, &jsValue));
    return jsValue;
}

static napi_value JSToBase(napi_env env, napi_callback_info info)
{
    size_t argc = K_SECOND_ARG_INDEX + K_INDEX_STEP;
    napi_value args[K_SECOND_ARG_INDEX + K_INDEX_STEP] = {nullptr};
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, args, nullptr, nullptr));
    if (argc < K_SECOND_ARG_INDEX + K_INDEX_STEP) {
        napi_throw_type_error(env, nullptr, "value and base are required");
        return nullptr;
    }

    int32_t value = 0;
    int32_t base = 0;
    if (!ReadInt32(env, args[K_FIRST_ARG_INDEX], "value must be a number", &value) ||
        !ReadInt32(env, args[K_SECOND_ARG_INDEX], "base must be a number", &base)) {
        return nullptr;
    }
    if (!CheckSafeInput(env, value, "value must be within safe range")) {
        return nullptr;
    }
    if (base < K_MIN_BASE || base > K_MAX_BASE) {
        napi_throw_range_error(env, nullptr, "base must be within two to thirty six");
        return nullptr;
    }
    return CreateTextResult(env, ToBaseString(value, base));
}

static napi_value JSFromBase(napi_env env, napi_callback_info info)
{
    size_t argc = K_SECOND_ARG_INDEX + K_INDEX_STEP;
    napi_value args[K_SECOND_ARG_INDEX + K_INDEX_STEP] = {nullptr};
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, args, nullptr, nullptr));
    if (argc < K_SECOND_ARG_INDEX + K_INDEX_STEP) {
        napi_throw_type_error(env, nullptr, "text and base are required");
        return nullptr;
    }

    int32_t base = 0;
    if (!ReadInt32(env, args[K_SECOND_ARG_INDEX], "base must be a number", &base)) {
        return nullptr;
    }
    if (base < K_MIN_BASE || base > K_MAX_BASE) {
        napi_throw_range_error(env, nullptr, "base must be within two to thirty six");
        return nullptr;
    }
    std::string text;
    if (!ReadText(env, args[K_FIRST_ARG_INDEX], &text)) {
        return nullptr;
    }
    int32_t value = 0;
    if (!FromBaseString(text, base, &value)) {
        napi_throw_error(env, "INVALID_DIGITS", "text must be digits for the given base");
        return nullptr;
    }
    napi_value jsValue = nullptr;
    NAPI_CALL(env, napi_create_int32(env, value, &jsValue));
    return jsValue;
}

static napi_value JSFormatThousands(napi_env env, napi_callback_info info)
{
    size_t argc = K_INDEX_STEP;
    napi_value args[K_INDEX_STEP] = {nullptr};
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, args, nullptr, nullptr));
    if (argc < K_INDEX_STEP) {
        napi_throw_type_error(env, nullptr, "one number is required");
        return nullptr;
    }

    int32_t value = 0;
    if (!ReadInt32(env, args[K_FIRST_ARG_INDEX], "value must be a number", &value)) {
        return nullptr;
    }
    if (!CheckSafeInput(env, value, "value must be within safe range")) {
        return nullptr;
    }
    return CreateTextResult(env, FormatThousands(value));
}

static napi_value JSOrdinal(napi_env env, napi_callback_info info)
{
    size_t argc = K_INDEX_STEP;
    napi_value args[K_INDEX_STEP] = {nullptr};
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, args, nullptr, nullptr));
    if (argc < K_INDEX_STEP) {
        napi_throw_type_error(env, nullptr, "one number is required");
        return nullptr;
    }

    int32_t value = 0;
    if (!ReadInt32(env, args[K_FIRST_ARG_INDEX], "value must be a number", &value)) {
        return nullptr;
    }
    if (!CheckSafeInput(env, value, "value must be within safe range")) {
        return nullptr;
    }
    return CreateTextResult(env, std::to_string(value) + OrdinalSuffix(value));
}

static napi_value JSIsPalindrome(napi_env env, napi_callback_info info)
{
    size_t argc = K_INDEX_STEP;
    napi_value args[K_INDEX_STEP] = {nullptr};
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, args, nullptr, nullptr));
    if (argc < K_INDEX_STEP) {
        napi_throw_type_error(env, nullptr, "one number is required");
        return nullptr;
    }

    int32_t value = 0;
    if (!ReadInt32(env, args[K_FIRST_ARG_INDEX], "value must be a number", &value)) {
        return nullptr;
    }
    if (!CheckSafeInput(env, value, "value must be within safe range")) {
        return nullptr;
    }

    napi_value jsResult = nullptr;
    NAPI_CALL(env, napi_get_boolean(env, value == ReverseDigits(value), &jsResult));
    return jsResult;
}

static napi_value JSDigitStats(napi_env env, napi_callback_info info)
{
    size_t argc = K_INDEX_STEP;
    napi_value args[K_INDEX_STEP] = {nullptr};
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, args, nullptr, nullptr));
    if (argc < K_INDEX_STEP) {
        napi_throw_type_error(env, nullptr, "one number is required");
        return nullptr;
    }

    int32_t value = 0;
    if (!ReadInt32(env, args[K_FIRST_ARG_INDEX], "value must be a number", &value)) {
        return nullptr;
    }
    if (!CheckSafeInput(env, value, "value must be within safe range")) {
        return nullptr;
    }

    int32_t sum = 0;
    int32_t count = 0;
    int32_t maxDigit = 0;
    int32_t minDigit = 0;
    ComputeDigitStats(value, &sum, &count, &maxDigit, &minDigit);
    napi_value result = nullptr;
    NAPI_CALL(env, napi_create_object(env, &result));
    SetNamedInt32(env, result, "sum", sum);
    SetNamedInt32(env, result, "count", count);
    SetNamedInt32(env, result, "maxDigit", maxDigit);
    SetNamedInt32(env, result, "minDigit", minDigit);
    SetNamedInt32(env, result, "reversed", ReverseDigits(value));
    return result;
}

static napi_value JSRoundToStep(napi_env env, napi_callback_info info)
{
    size_t argc = K_SECOND_ARG_INDEX + K_INDEX_STEP;
    napi_value args[K_SECOND_ARG_INDEX + K_INDEX_STEP] = {nullptr};
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, args, nullptr, nullptr));
    if (argc < K_SECOND_ARG_INDEX + K_INDEX_STEP) {
        napi_throw_type_error(env, nullptr, "value and step are required");
        return nullptr;
    }

    int32_t value = 0;
    int32_t step = 0;
    if (!ReadInt32(env, args[K_FIRST_ARG_INDEX], "value must be a number", &value) ||
        !ReadInt32(env, args[K_SECOND_ARG_INDEX], "step must be a number", &step)) {
        return nullptr;
    }
    if (!CheckSafeInput(env, value, "value must be within safe range")) {
        return nullptr;
    }
    if (step < K_MIN_ROUND_STEP || step > K_MAX_ROUND_STEP) {
        napi_throw_range_error(env, nullptr, "step must be within rounding range");
        return nullptr;
    }

    const int32_t safeStep = step > K_ZERO_DIFF ? step : K_ONE_VALUE;
    const int32_t remainder = value % safeStep;
    const int32_t lowered = value - remainder;
    const int32_t rounded = AbsInt32(remainder) * K_DOUBLE_VALUE >= safeStep
        ? lowered + (value < K_ZERO_DIFF ? -safeStep : safeStep)
        : lowered;
    napi_value jsResult = nullptr;
    NAPI_CALL(env, napi_create_int32(env, rounded, &jsResult));
    return jsResult;
}

napi_value CreateOverviewItem(napi_env env, size_t caseIndex)
{
    const auto spec = GetNumberCaseSpec(caseIndex);
    const int32_t romanValue = (spec.base - K_MIN_INPUT) % K_MAX_ROMAN + K_MIN_INPUT;
    napi_value item = nullptr;
    NAPI_CALL(env, napi_create_object(env, &item));
    SetNamedString(env, item, "name", spec.name);
    SetNamedInt32(env, item, "base", spec.base);
    SetNamedInt32(env, item, "step", spec.step);
    SetNamedString(env, item, "roman", ToRoman(romanValue));
    SetNamedString(env, item, "base36", ToBaseString(spec.base, K_MAX_BASE));
    SetNamedString(env, item, "thousands", FormatThousands(spec.base));
    return item;
}

static napi_value JSRunOverview(napi_env env, napi_callback_info info)
{
    size_t argc = K_INDEX_STEP;
    napi_value args[K_INDEX_STEP] = {nullptr};
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, args, nullptr, nullptr));

    napi_value array = nullptr;
    NAPI_CALL(env, napi_create_array_with_length(env, K_OVERVIEW_COUNT, &array));
    for (size_t caseIndex = 0; caseIndex < K_OVERVIEW_COUNT; caseIndex++) {
        napi_value item = CreateOverviewItem(env, caseIndex);
        if (item == nullptr) {
            return nullptr;
        }
        NAPI_CALL(env, napi_set_element(env, array, caseIndex, item));
    }
    return array;
}

const ExportSpec K_NAMED_EXPORTS[] = {
    {"toRoman", JSToRoman},
    {"fromRoman", JSFromRoman},
    {"toBase", JSToBase},
    {"fromBase", JSFromBase},
    {"formatThousands", JSFormatThousands},
    {"ordinal", JSOrdinal},
    {"isPalindrome", JSIsPalindrome},
    {"digitStats", JSDigitStats},
    {"roundToStep", JSRoundToStep},
    {"runOverview", JSRunOverview},
};
constexpr size_t K_NAMED_EXPORT_COUNT = sizeof(K_NAMED_EXPORTS) / sizeof(K_NAMED_EXPORTS[0]);

}  // namespace

static napi_value InitNumberFormatSuite(napi_env env, napi_value exports)
{
    std::vector<std::string> exportNames;
    std::vector<napi_property_descriptor> descriptors;
    descriptors.reserve(K_NAMED_EXPORT_COUNT + K_NUMBER_CASE_COUNT);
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
    exportNames.reserve(K_NUMBER_CASE_COUNT);
    for (size_t caseIndex = 0; caseIndex < K_NUMBER_CASE_COUNT; caseIndex++) {
        exportNames.emplace_back(
            BuildIndexedName("testNumberCase", caseIndex + K_FIRST_CASE_NUMBER));
        descriptors.push_back(napi_property_descriptor{
            exportNames.back().c_str(),
            nullptr,
            RunNumberCase,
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

static napi_module g_numberFormatSuiteModule = {
    .nm_version = K_MODULE_VERSION,
    .nm_flags = K_NO_MODULE_FLAGS,
    .nm_filename = nullptr,
    .nm_register_func = InitNumberFormatSuite,
    .nm_modname = "number_format_suite",
    .nm_priv = nullptr,
};

extern "C" __attribute__((constructor)) void RegisterNumberFormatSuiteModule(void)
{
    napi_module_register(&g_numberFormatSuiteModule);
}
