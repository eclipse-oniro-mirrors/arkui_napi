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

// This suite exercises Knuth-Morris-Pratt pattern matching over a small symbol
// alphabet. Each case compares the full KMP match-position list against a naive
// O(n*m) scan, checks the failure function against an independently computed
// longest-prefix-suffix table, and verifies the -1 sentinel exactly when no
// match exists. Fixtures cover overlapping runs, embedded matches, provably
// absent patterns, and patterns longer than the text.

namespace {

// === Constants ===

// --- Argument Counts ---
constexpr size_t K_ARGS_ZERO = 0;

// --- Case Count ---
constexpr size_t K_KMP_CASE_COUNT = 24;
constexpr size_t K_FIRST_CASE_NUMBER = 1;
constexpr int K_CASE_NUMBER_WIDTH = 2;

// --- Text Sizes ---
constexpr size_t K_KMP_TEXT_SIZE_CYCLE = 3;
constexpr size_t K_KMP_TEXT_SIZE_SMALL = 48;
constexpr size_t K_KMP_TEXT_SIZE_MEDIUM = 56;
constexpr size_t K_KMP_TEXT_SIZE_LARGE = 64;
constexpr size_t K_KMP_TEXT_SIZE_INDEX_SMALL = 0;
constexpr size_t K_KMP_TEXT_SIZE_INDEX_MEDIUM = 1;
constexpr size_t K_KMP_MAX_TEXT = K_KMP_TEXT_SIZE_LARGE;

// --- Pattern Sizes ---
constexpr size_t K_KMP_PATTERN_LEN_MIN = 4;
constexpr size_t K_KMP_PATTERN_LEN_SPAN = 5;
constexpr size_t K_KMP_OVERLAP_LEN_SPAN = 3;
constexpr size_t K_KMP_LONG_PATTERN_LEN = 72;
constexpr size_t K_KMP_MAX_PATTERN = K_KMP_LONG_PATTERN_LEN;
constexpr size_t K_KMP_FAILURE_CAPACITY = K_KMP_MAX_PATTERN + 1;
constexpr size_t K_KMP_FAILURE_FIRST_COMPUTED = 2;

// --- Generation Modes ---
constexpr size_t K_KMP_MODE_CYCLE = 4;
constexpr size_t K_KMP_MODE_OVERLAP = 0;
constexpr size_t K_KMP_MODE_EMBEDDED = 1;
constexpr size_t K_KMP_MODE_ABSENT = 2;
constexpr size_t K_KMP_MODE_OVERSIZE = 3;

// --- Alphabet & Mixing ---
constexpr size_t K_KMP_ALPHABET_SIZE = 3;
constexpr size_t K_KMP_BINARY_ALPHABET = 2;
constexpr size_t K_KMP_TEXT_MIX = 5;
constexpr size_t K_KMP_PATTERN_STEP = 2;
constexpr size_t K_KMP_PATTERN_MIX = 1;
constexpr size_t K_KMP_BREAK_PERIOD = 9;
constexpr int32_t K_SYMBOL_BASE_CHAR = 'a';

// --- Op Cycle ---
constexpr size_t K_KMP_OP_CYCLE = 3;
constexpr size_t K_KMP_OP_INDEX_FIRST_MATCH = 0;
constexpr size_t K_KMP_OP_INDEX_MATCH_COUNT = 1;

// --- Integer Basics ---
constexpr int32_t K_INT_ZERO = 0;
constexpr int32_t K_INT_ONE = 1;
constexpr int32_t K_KMP_NO_MATCH = -1;

// --- Text Size Category ---
constexpr size_t K_KMP_CATEGORY_SMALL_MAX = 48;
const char* const K_KMP_CATEGORY_LABEL_SMALL = "small";
const char* const K_KMP_CATEGORY_LABEL_LARGE = "large";
const char* const K_KMP_DIFFICULTY_LABEL = "linear_in_text";

// --- Mode Labels ---
const char* const K_KMP_MODE_LABEL_OVERLAP = "overlap";
const char* const K_KMP_MODE_LABEL_EMBEDDED = "embedded";
const char* const K_KMP_MODE_LABEL_ABSENT = "absent";
const char* const K_KMP_MODE_LABEL_OVERSIZE = "oversize";

// --- Op Labels ---
const char* const K_KMP_OP_LABEL_FIRST_MATCH = "FIRST_MATCH";
const char* const K_KMP_OP_LABEL_MATCH_COUNT = "MATCH_COUNT";
const char* const K_KMP_OP_LABEL_PREFIX_VALUE = "PREFIX_VALUE";

// --- Op Descriptions ---
const char* const K_KMP_OP_DESC_FIRST_MATCH = "index of the first pattern match in the text, -1 when absent";
const char* const K_KMP_OP_DESC_MATCH_COUNT = "number of pattern matches including overlapping ones";
const char* const K_KMP_OP_DESC_PREFIX_VALUE = "failure function value at the query position";

// --- Domain & Category Labels ---
const char* const K_KMP_DOMAIN_LABEL = "string_matching";
const char* const K_KMP_CATEGORY_LABEL = "kmp";

// --- Module Configuration ---
constexpr uint32_t K_MODULE_VERSION = 1;
constexpr uint32_t K_NO_MODULE_FLAGS = 0;

// === CaseSpec ===

enum class KmpOp {
    FIRST_MATCH,
    MATCH_COUNT,
    PREFIX_VALUE,
};

struct KmpCaseSpec {
    std::string name;
    KmpOp op;
    size_t caseNumber;
    size_t mode;
    size_t textLen;
    size_t patternLen;
    size_t queryPos;
    int32_t text[K_KMP_MAX_TEXT];
    int32_t pattern[K_KMP_MAX_PATTERN];
};

struct KmpDerived {
    int32_t firstMatch;
    int32_t naiveFirstMatch;
    int32_t matchCount;
    int32_t naiveMatchCount;
    int32_t matchMaxError;
    int32_t overlapCount;
    int32_t queryPrefixValue;
    int32_t naiveQueryPrefixValue;
    bool matchesNaiveCount;
    bool matchPositionsMatch;
    bool firstMatchMatches;
    bool failureMatchesNaive;
    bool failureBoundsHold;
    bool firstMatchSentinelHolds;
    bool overlapFixtureHolds;
    bool absentFixtureHolds;
    bool oversizeFixtureHolds;
    bool embeddedFixtureHolds;
    bool isSane;
};

struct KmpOutcome {
    int32_t result;
    int32_t failure[K_KMP_FAILURE_CAPACITY];
    int32_t naiveFailure[K_KMP_FAILURE_CAPACITY];
    int32_t matches[K_KMP_MAX_TEXT];
    int32_t naiveMatches[K_KMP_MAX_TEXT];
    KmpDerived derived;
};

// === Helpers: Naming & Case Lookup ===

std::string BuildIndexedName(const char* prefix, size_t caseNumber)
{
    std::string suffix = std::to_string(caseNumber);
    if (suffix.size() < static_cast<size_t>(K_CASE_NUMBER_WIDTH)) {
        suffix.insert(0, static_cast<std::string::size_type>(K_CASE_NUMBER_WIDTH - suffix.size()), '0');
    }
    return std::string(prefix) + suffix;
}

size_t GetCaseIndex(void* data)
{
    return static_cast<size_t>(reinterpret_cast<uintptr_t>(data));
}

KmpOp ResolveKmpOp(size_t caseNumber)
{
    const size_t cycle = caseNumber % K_KMP_OP_CYCLE;
    if (cycle == K_KMP_OP_INDEX_FIRST_MATCH) {
        return KmpOp::FIRST_MATCH;
    }
    if (cycle == K_KMP_OP_INDEX_MATCH_COUNT) {
        return KmpOp::MATCH_COUNT;
    }
    return KmpOp::PREFIX_VALUE;
}

size_t ResolveKmpTextSize(size_t caseNumber)
{
    const size_t cycle = caseNumber % K_KMP_TEXT_SIZE_CYCLE;
    if (cycle == K_KMP_TEXT_SIZE_INDEX_SMALL) {
        return K_KMP_TEXT_SIZE_SMALL;
    }
    if (cycle == K_KMP_TEXT_SIZE_INDEX_MEDIUM) {
        return K_KMP_TEXT_SIZE_MEDIUM;
    }
    return K_KMP_TEXT_SIZE_LARGE;
}

void BuildKmpText(KmpCaseSpec& spec)
{
    for (size_t i = 0; i < spec.textLen; i++) {
        if (spec.mode == K_KMP_MODE_OVERLAP) {
            spec.text[i] = ((i % K_KMP_BREAK_PERIOD) == K_KMP_BREAK_PERIOD - 1) ? K_INT_ONE : K_INT_ZERO;
        } else if (spec.mode == K_KMP_MODE_ABSENT) {
            spec.text[i] = static_cast<int32_t>((i + spec.caseNumber) % K_KMP_BINARY_ALPHABET);
        } else {
            spec.text[i] = static_cast<int32_t>((i * i + spec.caseNumber * K_KMP_TEXT_MIX) % K_KMP_ALPHABET_SIZE);
        }
    }
}

void BuildKmpPattern(KmpCaseSpec& spec)
{
    for (size_t j = 0; j < spec.patternLen; j++) {
        if (spec.mode == K_KMP_MODE_OVERLAP) {
            spec.pattern[j] = K_INT_ZERO;
        } else if (spec.mode == K_KMP_MODE_EMBEDDED) {
            const size_t mixed = j * K_KMP_PATTERN_STEP + spec.caseNumber * K_KMP_PATTERN_MIX;
            spec.pattern[j] = static_cast<int32_t>(mixed % K_KMP_ALPHABET_SIZE);
        } else if (spec.mode == K_KMP_MODE_ABSENT) {
            spec.pattern[j] = (j == spec.patternLen - 1) ? static_cast<int32_t>(K_KMP_BINARY_ALPHABET)
                : static_cast<int32_t>((j + spec.caseNumber) % K_KMP_BINARY_ALPHABET);
        } else {
            spec.pattern[j] = static_cast<int32_t>((j + spec.caseNumber) % K_KMP_ALPHABET_SIZE);
        }
    }
    if (spec.mode == K_KMP_MODE_EMBEDDED) {
        const size_t pos = spec.caseNumber % (spec.textLen - spec.patternLen + 1);
        for (size_t j = 0; j < spec.patternLen; j++) {
            spec.text[pos + j] = spec.pattern[j];
        }
    }
}

KmpCaseSpec GetKmpCaseSpec(size_t caseIndex)
{
    KmpCaseSpec spec;
    spec.caseNumber = caseIndex + K_FIRST_CASE_NUMBER;
    spec.name = BuildIndexedName("kmpCase", spec.caseNumber);
    spec.op = ResolveKmpOp(spec.caseNumber);
    spec.mode = spec.caseNumber % K_KMP_MODE_CYCLE;
    spec.textLen = ResolveKmpTextSize(spec.caseNumber);
    spec.patternLen = K_KMP_PATTERN_LEN_MIN + (spec.caseNumber % K_KMP_PATTERN_LEN_SPAN);
    if (spec.mode == K_KMP_MODE_OVERLAP) {
        spec.patternLen = K_KMP_PATTERN_LEN_MIN + (spec.caseNumber % K_KMP_OVERLAP_LEN_SPAN);
    }
    if (spec.mode == K_KMP_MODE_OVERSIZE) {
        spec.patternLen = K_KMP_LONG_PATTERN_LEN;
    }
    BuildKmpText(spec);
    BuildKmpPattern(spec);
    spec.queryPos = (spec.caseNumber - K_FIRST_CASE_NUMBER) % spec.patternLen;
    return spec;
}

const char* KmpModeLabel(size_t mode)
{
    if (mode == K_KMP_MODE_OVERLAP) {
        return K_KMP_MODE_LABEL_OVERLAP;
    }
    if (mode == K_KMP_MODE_EMBEDDED) {
        return K_KMP_MODE_LABEL_EMBEDDED;
    }
    if (mode == K_KMP_MODE_ABSENT) {
        return K_KMP_MODE_LABEL_ABSENT;
    }
    return K_KMP_MODE_LABEL_OVERSIZE;
}

const char* KmpOpLabel(KmpOp op)
{
    if (op == KmpOp::FIRST_MATCH) {
        return K_KMP_OP_LABEL_FIRST_MATCH;
    }
    if (op == KmpOp::MATCH_COUNT) {
        return K_KMP_OP_LABEL_MATCH_COUNT;
    }
    return K_KMP_OP_LABEL_PREFIX_VALUE;
}

const char* KmpOpDescription(KmpOp op)
{
    if (op == KmpOp::FIRST_MATCH) {
        return K_KMP_OP_DESC_FIRST_MATCH;
    }
    if (op == KmpOp::MATCH_COUNT) {
        return K_KMP_OP_DESC_MATCH_COUNT;
    }
    return K_KMP_OP_DESC_PREFIX_VALUE;
}

// === Helpers: Object Property Setters ===

bool SetNamedInt32(napi_env env, napi_value object, const char* name, int32_t value)
{
    napi_value napiValue = nullptr;
    if (napi_create_int32(env, value, &napiValue) != napi_ok) {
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

bool SetNamedBool(napi_env env, napi_value object, const char* name, bool value)
{
    napi_value napiValue = nullptr;
    if (napi_get_boolean(env, value, &napiValue) != napi_ok) {
        return false;
    }
    return napi_set_named_property(env, object, name, napiValue) == napi_ok;
}

napi_value BuildIntArray(napi_env env, const int32_t values[], size_t count)
{
    napi_value array = nullptr;
    NAPI_CALL(env, napi_create_array_with_length(env, count, &array));
    for (size_t i = 0; i < count; i++) {
        napi_value element = nullptr;
        NAPI_CALL(env, napi_create_int32(env, values[i], &element));
        NAPI_CALL(env, napi_set_element(env, array, static_cast<uint32_t>(i), element));
    }
    return array;
}

std::string SymbolsToString(const int32_t symbols[], size_t count)
{
    std::string text;
    text.reserve(count);
    for (size_t i = 0; i < count; i++) {
        text.push_back(static_cast<char>(K_SYMBOL_BASE_CHAR + symbols[i]));
    }
    return text;
}

// === Helpers: KMP Failure Function & Search ===

int32_t Abs32(int32_t value)
{
    return (value < K_INT_ZERO) ? -value : value;
}

void ComputeKmpFailure(const int32_t pattern[], size_t patternLen, int32_t failure[])
{
    failure[0] = K_KMP_NO_MATCH;
    failure[1] = K_INT_ZERO;
    size_t matched = 0;
    for (size_t i = K_KMP_FAILURE_FIRST_COMPUTED; i <= patternLen; i++) {
        while (matched > 0 && pattern[i - 1] != pattern[matched]) {
            matched = static_cast<size_t>(failure[matched]);
        }
        if (pattern[i - 1] == pattern[matched]) {
            matched++;
        }
        failure[i] = static_cast<int32_t>(matched);
    }
}

bool KmpRangeEqual(const int32_t pattern[], size_t left, size_t right, size_t len)
{
    for (size_t j = 0; j < len; j++) {
        if (pattern[left + j] != pattern[right + j]) {
            return false;
        }
    }
    return true;
}

void NaivePrefixTable(const int32_t pattern[], size_t patternLen, int32_t naiveFailure[])
{
    naiveFailure[0] = K_KMP_NO_MATCH;
    for (size_t i = 1; i <= patternLen; i++) {
        size_t best = 0;
        for (size_t k = i - 1; k >= 1; k--) {
            if (KmpRangeEqual(pattern, 0, i - k, k)) {
                best = k;
                break;
            }
        }
        naiveFailure[i] = static_cast<int32_t>(best);
    }
}

size_t KmpSearch(const int32_t text[], size_t textLen, const int32_t pattern[], size_t patternLen,
    const int32_t failure[], int32_t matches[])
{
    size_t count = 0;
    size_t matched = 0;
    for (size_t i = 0; i < textLen; i++) {
        while (matched > 0 && text[i] != pattern[matched]) {
            matched = static_cast<size_t>(failure[matched]);
        }
        if (text[i] == pattern[matched]) {
            matched++;
        }
        if (matched == patternLen) {
            if (count < K_KMP_MAX_TEXT) {
                matches[count] = static_cast<int32_t>(i + 1 - patternLen);
            }
            count++;
            matched = static_cast<size_t>(failure[matched]);
        }
    }
    return count;
}

size_t NaiveSearch(const int32_t text[], size_t textLen, const int32_t pattern[], size_t patternLen,
    int32_t matches[])
{
    size_t count = 0;
    for (size_t pos = 0; pos + patternLen <= textLen; pos++) {
        bool equal = true;
        for (size_t j = 0; j < patternLen; j++) {
            if (text[pos + j] != pattern[j]) {
                equal = false;
                break;
            }
        }
        if (equal && count < K_KMP_MAX_TEXT) {
            matches[count] = static_cast<int32_t>(pos);
            count++;
        }
    }
    return count;
}

// === Helpers: Derived Invariants ===

void ComputeKmpArrays(const KmpCaseSpec& spec, KmpOutcome& outcome)
{
    ComputeKmpFailure(spec.pattern, spec.patternLen, outcome.failure);
    NaivePrefixTable(spec.pattern, spec.patternLen, outcome.naiveFailure);
    const size_t found = KmpSearch(spec.text, spec.textLen, spec.pattern, spec.patternLen,
        outcome.failure, outcome.matches);
    const size_t naiveFound = NaiveSearch(spec.text, spec.textLen, spec.pattern, spec.patternLen,
        outcome.naiveMatches);
    outcome.derived.matchCount = static_cast<int32_t>(found);
    outcome.derived.naiveMatchCount = static_cast<int32_t>(naiveFound);
}

void ComputeKmpMatchMetrics(const KmpCaseSpec& spec, KmpOutcome& outcome)
{
    KmpDerived& derived = outcome.derived;
    derived.firstMatch = (derived.matchCount > K_INT_ZERO) ? outcome.matches[0] : K_KMP_NO_MATCH;
    derived.naiveFirstMatch = (derived.naiveMatchCount > K_INT_ZERO) ? outcome.naiveMatches[0] : K_KMP_NO_MATCH;
    derived.matchMaxError = Abs32(derived.matchCount - derived.naiveMatchCount);
    if (derived.matchCount == derived.naiveMatchCount) {
        for (size_t i = 0; i < static_cast<size_t>(derived.matchCount); i++) {
            const int32_t diff = Abs32(outcome.matches[i] - outcome.naiveMatches[i]);
            if (diff > derived.matchMaxError) {
                derived.matchMaxError = diff;
            }
        }
    }
    derived.overlapCount = K_INT_ZERO;
    for (size_t i = 1; i < static_cast<size_t>(derived.matchCount); i++) {
        if (outcome.matches[i] - outcome.matches[i - 1] < static_cast<int32_t>(spec.patternLen)) {
            derived.overlapCount++;
        }
    }
    derived.queryPrefixValue = outcome.failure[spec.queryPos];
    derived.naiveQueryPrefixValue = outcome.naiveFailure[spec.queryPos];
}

void FinalizeKmpChecks(const KmpCaseSpec& spec, KmpOutcome& outcome)
{
    KmpDerived& derived = outcome.derived;
    derived.failureMatchesNaive = true;
    derived.failureBoundsHold = true;
    for (size_t i = 0; i <= spec.patternLen; i++) {
        if (outcome.failure[i] != outcome.naiveFailure[i]) {
            derived.failureMatchesNaive = false;
        }
        if (outcome.failure[i] < K_KMP_NO_MATCH || outcome.failure[i] >= static_cast<int32_t>(spec.patternLen)) {
            derived.failureBoundsHold = false;
        }
    }
    derived.matchesNaiveCount = derived.matchCount == derived.naiveMatchCount;
    derived.matchPositionsMatch = derived.matchMaxError == K_INT_ZERO;
    derived.firstMatchMatches = derived.firstMatch == derived.naiveFirstMatch;
    derived.firstMatchSentinelHolds = (derived.firstMatch == K_KMP_NO_MATCH) == (derived.naiveMatchCount == K_INT_ZERO);
    derived.overlapFixtureHolds = spec.mode != K_KMP_MODE_OVERLAP || derived.overlapCount > K_INT_ZERO;
    derived.absentFixtureHolds = spec.mode != K_KMP_MODE_ABSENT || derived.matchCount == K_INT_ZERO;
    derived.oversizeFixtureHolds = spec.mode != K_KMP_MODE_OVERSIZE ||
        (spec.patternLen > spec.textLen && derived.matchCount == K_INT_ZERO);
    derived.embeddedFixtureHolds = spec.mode != K_KMP_MODE_EMBEDDED || derived.matchCount > K_INT_ZERO;
    derived.isSane = derived.matchesNaiveCount && derived.matchPositionsMatch && derived.firstMatchMatches &&
        derived.failureMatchesNaive && derived.failureBoundsHold && derived.firstMatchSentinelHolds &&
        derived.overlapFixtureHolds && derived.absentFixtureHolds && derived.oversizeFixtureHolds &&
        derived.embeddedFixtureHolds;
}

int32_t ResolveKmpResult(KmpOp op, const KmpDerived& derived)
{
    if (op == KmpOp::FIRST_MATCH) {
        return derived.firstMatch;
    }
    if (op == KmpOp::MATCH_COUNT) {
        return derived.matchCount;
    }
    return derived.queryPrefixValue;
}

KmpOutcome SolveKmp(const KmpCaseSpec& spec)
{
    KmpOutcome outcome;
    ComputeKmpArrays(spec, outcome);
    ComputeKmpMatchMetrics(spec, outcome);
    FinalizeKmpChecks(spec, outcome);
    outcome.result = ResolveKmpResult(spec.op, outcome.derived);
    return outcome;
}

// === Result Building ===

void SetKmpMetricProperties(napi_env env, napi_value result, const KmpDerived& derived)
{
    SetNamedInt32(env, result, "firstMatch", derived.firstMatch);
    SetNamedInt32(env, result, "naiveFirstMatch", derived.naiveFirstMatch);
    SetNamedInt32(env, result, "matchCount", derived.matchCount);
    SetNamedInt32(env, result, "naiveMatchCount", derived.naiveMatchCount);
    SetNamedInt32(env, result, "matchMaxError", derived.matchMaxError);
    SetNamedInt32(env, result, "overlapCount", derived.overlapCount);
    SetNamedInt32(env, result, "queryPrefixValue", derived.queryPrefixValue);
    SetNamedInt32(env, result, "naiveQueryPrefixValue", derived.naiveQueryPrefixValue);
}

void SetKmpCheckProperties(napi_env env, napi_value result, const KmpDerived& derived)
{
    SetNamedBool(env, result, "matchesNaiveCount", derived.matchesNaiveCount);
    SetNamedBool(env, result, "matchPositionsMatch", derived.matchPositionsMatch);
    SetNamedBool(env, result, "firstMatchMatches", derived.firstMatchMatches);
    SetNamedBool(env, result, "failureMatchesNaive", derived.failureMatchesNaive);
    SetNamedBool(env, result, "failureBoundsHold", derived.failureBoundsHold);
    SetNamedBool(env, result, "firstMatchSentinelHolds", derived.firstMatchSentinelHolds);
    SetNamedBool(env, result, "overlapFixtureHolds", derived.overlapFixtureHolds);
    SetNamedBool(env, result, "absentFixtureHolds", derived.absentFixtureHolds);
    SetNamedBool(env, result, "oversizeFixtureHolds", derived.oversizeFixtureHolds);
    SetNamedBool(env, result, "embeddedFixtureHolds", derived.embeddedFixtureHolds);
    SetNamedBool(env, result, "isSane", derived.isSane);
}

void SetKmpHeaderProperties(napi_env env, napi_value result, const KmpCaseSpec& spec,
    const KmpOutcome& outcome)
{
    SetNamedString(env, result, "name", spec.name);
    SetNamedString(env, result, "category", K_KMP_CATEGORY_LABEL);
    SetNamedString(env, result, "domain", K_KMP_DOMAIN_LABEL);
    SetNamedString(env, result, "op", KmpOpLabel(spec.op));
    SetNamedString(env, result, "description", KmpOpDescription(spec.op));
    SetNamedInt32(env, result, "caseNumber", static_cast<int32_t>(spec.caseNumber));
    SetNamedInt32(env, result, "textLen", static_cast<int32_t>(spec.textLen));
    SetNamedInt32(env, result, "patternLen", static_cast<int32_t>(spec.patternLen));
    SetNamedInt32(env, result, "queryPos", static_cast<int32_t>(spec.queryPos));
    SetNamedInt32(env, result, "result", outcome.result);
    SetNamedString(env, result, "text", SymbolsToString(spec.text, spec.textLen));
    SetNamedString(env, result, "pattern", SymbolsToString(spec.pattern, spec.patternLen));
    SetNamedString(env, result, "modeLabel", KmpModeLabel(spec.mode));
    const char* sizeCategory = (spec.textLen <= K_KMP_CATEGORY_SMALL_MAX)
        ? K_KMP_CATEGORY_LABEL_SMALL : K_KMP_CATEGORY_LABEL_LARGE;
    SetNamedString(env, result, "sizeCategory", sizeCategory);
    SetNamedString(env, result, "difficultyLabel", K_KMP_DIFFICULTY_LABEL);
}

bool SetKmpArrayProperty(napi_env env, napi_value result, const char* name, const int32_t values[], size_t size)
{
    napi_value array = BuildIntArray(env, values, size);
    if (array == nullptr) {
        return false;
    }
    return napi_set_named_property(env, result, name, array) == napi_ok;
}

bool SetKmpArrayProperties(napi_env env, napi_value result, const KmpCaseSpec& spec, const KmpOutcome& outcome)
{
    if (!SetKmpArrayProperty(env, result, "failure", outcome.failure, spec.patternLen + 1)) {
        return false;
    }
    if (!SetKmpArrayProperty(env, result, "naiveFailure", outcome.naiveFailure, spec.patternLen + 1)) {
        return false;
    }
    if (!SetKmpArrayProperty(env, result, "matches", outcome.matches,
        static_cast<size_t>(outcome.derived.matchCount))) {
        return false;
    }
    return SetKmpArrayProperty(env, result, "naiveMatches", outcome.naiveMatches,
        static_cast<size_t>(outcome.derived.naiveMatchCount));
}

napi_value BuildKmpResult(napi_env env, const KmpCaseSpec& spec, const KmpOutcome& outcome)
{
    napi_value result = nullptr;
    NAPI_CALL(env, napi_create_object(env, &result));
    SetKmpHeaderProperties(env, result, spec, outcome);
    SetKmpMetricProperties(env, result, outcome.derived);
    SetKmpCheckProperties(env, result, outcome.derived);
    SetKmpArrayProperties(env, result, spec, outcome);
    return result;
}

// === Test Entry ===

static napi_value RunKmpCase(napi_env env, napi_callback_info info)
{
    void* data = nullptr;
    size_t argc = K_ARGS_ZERO;
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, nullptr, nullptr, &data));
    const size_t caseIndex = GetCaseIndex(data);
    if (caseIndex >= K_KMP_CASE_COUNT) {
        napi_throw_error(env, nullptr, "invalid kmp case");
        return nullptr;
    }
    const auto spec = GetKmpCaseSpec(caseIndex);
    const KmpOutcome outcome = SolveKmp(spec);
    return BuildKmpResult(env, spec, outcome);
}

}  // namespace

static napi_value InitKmpSuite(napi_env env, napi_value exports)
{
    std::vector<std::string> exportNames;
    std::vector<napi_property_descriptor> descriptors(K_KMP_CASE_COUNT);
    exportNames.reserve(K_KMP_CASE_COUNT);
    for (size_t caseIndex = 0; caseIndex < K_KMP_CASE_COUNT; caseIndex++) {
        exportNames.emplace_back(BuildIndexedName("testKmpCase", caseIndex + K_FIRST_CASE_NUMBER));
        descriptors[caseIndex] = napi_property_descriptor{exportNames.back().c_str(), nullptr, RunKmpCase,
            nullptr, nullptr, nullptr, napi_default,
            reinterpret_cast<void*>(static_cast<uintptr_t>(caseIndex))};
    }
    NAPI_CALL(env, napi_define_properties(env, exports, descriptors.size(), descriptors.data()));
    return exports;
}

static napi_module g_kmpSuiteModule = {
    .nm_version = K_MODULE_VERSION,
    .nm_flags = K_NO_MODULE_FLAGS,
    .nm_filename = nullptr,
    .nm_register_func = InitKmpSuite,
    .nm_modname = "kmp_suite",
    .nm_priv = nullptr,
};

extern "C" __attribute__((constructor)) void RegisterKmpSuiteModule(void)
{
    napi_module_register(&g_kmpSuiteModule);
}
