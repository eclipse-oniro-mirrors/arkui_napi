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

// This suite exercises the fast Walsh-Hadamard transform over integers. Each
// case cross-checks the butterfly transform against the naive Hadamard matrix
// definition and verifies exact invariants: the energy identity, the DC bin
// equal to the input sum, and a zero-error inverse round trip. XOR convolution
// is checked against its naive definition and its closed-form sum identity.
// Only integer arithmetic is used, so every check is exact rather than tolerant.

namespace {

// === Constants ===

// --- Argument Counts ---
constexpr size_t K_ARGS_ZERO = 0;

// --- Case Count ---
constexpr size_t K_WALSH_CASE_COUNT = 24;
constexpr size_t K_FIRST_CASE_NUMBER = 1;
constexpr int K_CASE_NUMBER_WIDTH = 2;

// --- Transform Sizes ---
constexpr size_t K_WALSH_MAX_SIZE = 32;
constexpr size_t K_WALSH_SIZE_CYCLE = 3;
constexpr size_t K_WALSH_SIZE_SMALL = 8;
constexpr size_t K_WALSH_SIZE_MEDIUM = 16;
constexpr size_t K_WALSH_SIZE_LARGE = 32;
constexpr size_t K_WALSH_SIZE_INDEX_SMALL = 0;
constexpr size_t K_WALSH_SIZE_INDEX_MEDIUM = 1;

// --- Op Cycle ---
constexpr size_t K_WALSH_OP_CYCLE = 3;
constexpr size_t K_WALSH_OP_INDEX_FORWARD_BIN = 0;
constexpr size_t K_WALSH_OP_INDEX_XOR_CONVOLVE = 1;
constexpr size_t K_WALSH_OP_INDEX_ROUNDTRIP = 2;

// --- Signal Generation ---
constexpr size_t K_SIGNAL_MODULUS = 16;
constexpr int32_t K_SIGNAL_OFFSET = 8;
constexpr size_t K_SIGNAL_CASE_MIX = 3;

// --- Integer Basics ---
constexpr int32_t K_INT_ZERO = 0;
constexpr int32_t K_INT_ONE = 1;
constexpr int32_t K_INT_TWO = 2;
constexpr int32_t K_INT_MINUS_ONE = -1;

// --- Size Category & Difficulty ---
constexpr size_t K_WALSH_CATEGORY_SMALL_MAX = 8;
const char* const K_WALSH_CATEGORY_LABEL_SMALL = "small";
const char* const K_WALSH_CATEGORY_LABEL_LARGE = "large";
const char* const K_WALSH_DIFFICULTY_LABEL = "butterfly_log_linear";

// --- Op Labels ---
const char* const K_WALSH_OP_LABEL_FORWARD_BIN = "FORWARD_BIN";
const char* const K_WALSH_OP_LABEL_XOR_CONVOLVE = "XOR_CONVOLVE";
const char* const K_WALSH_OP_LABEL_ROUNDTRIP = "ROUNDTRIP_ERROR";

// --- Op Descriptions ---
const char* const K_WALSH_OP_DESC_FORWARD_BIN = "transform coefficient at the query bin";
const char* const K_WALSH_OP_DESC_XOR_CONVOLVE = "xor convolution of the signal with itself at the query index";
const char* const K_WALSH_OP_DESC_ROUNDTRIP = "largest absolute error after forward then inverse transform";

// --- Domain & Category Labels ---
const char* const K_WALSH_DOMAIN_LABEL = "integer_transform";
const char* const K_WALSH_CATEGORY_LABEL = "walsh_hadamard";

// --- Module Configuration ---
constexpr uint32_t K_MODULE_VERSION = 1;
constexpr uint32_t K_NO_MODULE_FLAGS = 0;

// === CaseSpec ===

enum class WalshOp {
    FORWARD_BIN,
    XOR_CONVOLVE,
    ROUNDTRIP_ERROR,
};

struct WalshCaseSpec {
    std::string name;
    WalshOp op;
    size_t caseNumber;
    size_t size;
    size_t queryIndex;
    int32_t signal[K_WALSH_MAX_SIZE];
};

struct WalshDerived {
    int32_t inputSum;
    int32_t inputEnergy;
    int32_t transformEnergy;
    int32_t naiveEnergy;
    int32_t dcCoefficient;
    int32_t peakMagnitude;
    int32_t roundTripMaxError;
    int32_t involutionMaxError;
    int32_t convolutionSum;
    int32_t expectedConvolutionSum;
    int32_t naiveMaxError;
    int32_t convolutionNaiveMaxError;
    int32_t zeroCrossings;
    size_t peakBin;
    bool energyIdentityHolds;
    bool naiveEnergyMatches;
    bool dcMatchesSum;
    bool roundTripHolds;
    bool involutionHolds;
    bool convolutionSumHolds;
    bool matchesNaive;
    bool convolutionMatchesNaive;
    bool isSane;
};

struct WalshOutcome {
    int32_t result;
    int32_t transform[K_WALSH_MAX_SIZE];
    int32_t naiveTransform[K_WALSH_MAX_SIZE];
    int32_t restored[K_WALSH_MAX_SIZE];
    int32_t convolution[K_WALSH_MAX_SIZE];
    int32_t signRow[K_WALSH_MAX_SIZE];
    WalshDerived derived;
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

size_t ResolveWalshSize(size_t caseNumber)
{
    const size_t cycle = caseNumber % K_WALSH_SIZE_CYCLE;
    if (cycle == K_WALSH_SIZE_INDEX_SMALL) {
        return K_WALSH_SIZE_SMALL;
    }
    if (cycle == K_WALSH_SIZE_INDEX_MEDIUM) {
        return K_WALSH_SIZE_MEDIUM;
    }
    return K_WALSH_SIZE_LARGE;
}

WalshOp ResolveWalshOp(size_t caseNumber)
{
    const size_t cycle = caseNumber % K_WALSH_OP_CYCLE;
    if (cycle == K_WALSH_OP_INDEX_FORWARD_BIN) {
        return WalshOp::FORWARD_BIN;
    }
    if (cycle == K_WALSH_OP_INDEX_XOR_CONVOLVE) {
        return WalshOp::XOR_CONVOLVE;
    }
    return WalshOp::ROUNDTRIP_ERROR;
}

WalshCaseSpec GetWalshCaseSpec(size_t caseIndex)
{
    const size_t caseNumber = caseIndex + K_FIRST_CASE_NUMBER;
    WalshCaseSpec spec;
    spec.name = BuildIndexedName("walshCase", caseNumber);
    spec.caseNumber = caseNumber;
    spec.size = ResolveWalshSize(caseNumber);
    spec.queryIndex = (caseNumber - K_FIRST_CASE_NUMBER) % spec.size;
    spec.op = ResolveWalshOp(caseNumber);
    for (size_t i = 0; i < K_WALSH_MAX_SIZE; i++) {
        spec.signal[i] = K_INT_ZERO;
    }
    for (size_t i = 0; i < spec.size; i++) {
        const size_t mixed = i * i + caseNumber * K_SIGNAL_CASE_MIX;
        spec.signal[i] = static_cast<int32_t>(mixed % K_SIGNAL_MODULUS) - K_SIGNAL_OFFSET;
    }
    return spec;
}

const char* WalshOpLabel(WalshOp op)
{
    if (op == WalshOp::FORWARD_BIN) {
        return K_WALSH_OP_LABEL_FORWARD_BIN;
    }
    if (op == WalshOp::XOR_CONVOLVE) {
        return K_WALSH_OP_LABEL_XOR_CONVOLVE;
    }
    return K_WALSH_OP_LABEL_ROUNDTRIP;
}

const char* WalshOpDescription(WalshOp op)
{
    if (op == WalshOp::FORWARD_BIN) {
        return K_WALSH_OP_DESC_FORWARD_BIN;
    }
    if (op == WalshOp::XOR_CONVOLVE) {
        return K_WALSH_OP_DESC_XOR_CONVOLVE;
    }
    return K_WALSH_OP_DESC_ROUNDTRIP;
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

// === Helpers: Integer Arithmetic ===

int32_t Abs32(int32_t value)
{
    return (value < K_INT_ZERO) ? -value : value;
}

int32_t Popcount32(int32_t value)
{
    int32_t count = K_INT_ZERO;
    int32_t remaining = value;
    while (remaining != K_INT_ZERO) {
        remaining &= remaining - K_INT_ONE;
        count++;
    }
    return count;
}

int32_t HadamardSign(size_t row, size_t col)
{
    const int32_t overlap = static_cast<int32_t>(row & col);
    const bool oddParity = (Popcount32(overlap) % K_INT_TWO) != K_INT_ZERO;
    return oddParity ? K_INT_MINUS_ONE : K_INT_ONE;
}

int32_t SumValues(const int32_t values[], size_t size)
{
    int32_t sum = K_INT_ZERO;
    for (size_t i = 0; i < size; i++) {
        sum += values[i];
    }
    return sum;
}

int32_t SumSquares(const int32_t values[], size_t size)
{
    int32_t sum = K_INT_ZERO;
    for (size_t i = 0; i < size; i++) {
        sum += values[i] * values[i];
    }
    return sum;
}

size_t PeakBin(const int32_t values[], size_t size)
{
    size_t best = 0;
    for (size_t i = 1; i < size; i++) {
        if (Abs32(values[i]) > Abs32(values[best])) {
            best = i;
        }
    }
    return best;
}

int32_t MaxAbsDiff(const int32_t left[], const int32_t right[], size_t size)
{
    int32_t worst = K_INT_ZERO;
    for (size_t i = 0; i < size; i++) {
        const int32_t diff = Abs32(left[i] - right[i]);
        if (diff > worst) {
            worst = diff;
        }
    }
    return worst;
}

void CopyValues(const int32_t source[], int32_t target[], size_t size)
{
    for (size_t i = 0; i < size; i++) {
        target[i] = source[i];
    }
}

void ScaleValues(const int32_t source[], int32_t target[], size_t size, int32_t factor)
{
    for (size_t i = 0; i < size; i++) {
        target[i] = source[i] * factor;
    }
}

void BuildSignRow(int32_t output[], size_t row, size_t size)
{
    for (size_t col = 0; col < size; col++) {
        output[col] = HadamardSign(row, col);
    }
}

int32_t CountZeroCrossings(const int32_t values[], size_t size)
{
    int32_t crossings = K_INT_ZERO;
    for (size_t i = 1; i < size; i++) {
        if (values[i] != values[i - 1]) {
            crossings++;
        }
    }
    return crossings;
}

// === Helpers: Walsh-Hadamard Transform ===

void FwhtInPlace(int32_t values[], size_t size, bool inverse)
{
    for (size_t len = 1; len < size; len *= K_INT_TWO) {
        const size_t step = len * static_cast<size_t>(K_INT_TWO);
        for (size_t base = 0; base < size; base += step) {
            for (size_t offset = 0; offset < len; offset++) {
                const int32_t left = values[base + offset];
                const int32_t right = values[base + offset + len];
                values[base + offset] = left + right;
                values[base + offset + len] = left - right;
            }
        }
    }
    if (inverse) {
        for (size_t i = 0; i < size; i++) {
            values[i] /= static_cast<int32_t>(size);
        }
    }
}

void NaiveTransform(const int32_t signal[], int32_t output[], size_t size)
{
    for (size_t row = 0; row < size; row++) {
        int32_t sum = K_INT_ZERO;
        for (size_t col = 0; col < size; col++) {
            sum += HadamardSign(row, col) * signal[col];
        }
        output[row] = sum;
    }
}

void XorConvolve(const int32_t left[], const int32_t right[], int32_t output[], size_t size)
{
    int32_t leftSpectrum[K_WALSH_MAX_SIZE];
    int32_t rightSpectrum[K_WALSH_MAX_SIZE];
    CopyValues(left, leftSpectrum, size);
    CopyValues(right, rightSpectrum, size);
    FwhtInPlace(leftSpectrum, size, false);
    FwhtInPlace(rightSpectrum, size, false);
    for (size_t i = 0; i < size; i++) {
        output[i] = leftSpectrum[i] * rightSpectrum[i];
    }
    FwhtInPlace(output, size, true);
}

void NaiveXorConvolve(const int32_t left[], const int32_t right[], int32_t output[], size_t size)
{
    for (size_t i = 0; i < size; i++) {
        int32_t sum = K_INT_ZERO;
        for (size_t j = 0; j < size; j++) {
            sum += left[j] * right[i ^ j];
        }
        output[i] = sum;
    }
}

// === Helpers: Derived Invariants ===

void ComputeWalshArrays(const WalshCaseSpec& spec, WalshOutcome& outcome)
{
    CopyValues(spec.signal, outcome.transform, spec.size);
    FwhtInPlace(outcome.transform, spec.size, false);
    NaiveTransform(spec.signal, outcome.naiveTransform, spec.size);
    CopyValues(outcome.transform, outcome.restored, spec.size);
    FwhtInPlace(outcome.restored, spec.size, true);
    XorConvolve(spec.signal, spec.signal, outcome.convolution, spec.size);
    BuildSignRow(outcome.signRow, spec.queryIndex, spec.size);
}

void ComputeWalshSpectralMetrics(const WalshCaseSpec& spec, WalshOutcome& outcome)
{
    WalshDerived& derived = outcome.derived;
    derived.inputSum = SumValues(spec.signal, spec.size);
    derived.inputEnergy = SumSquares(spec.signal, spec.size);
    derived.transformEnergy = SumSquares(outcome.transform, spec.size);
    derived.naiveEnergy = SumSquares(outcome.naiveTransform, spec.size);
    derived.dcCoefficient = outcome.transform[0];
    derived.peakBin = PeakBin(outcome.transform, spec.size);
    derived.peakMagnitude = Abs32(outcome.transform[derived.peakBin]);
    derived.zeroCrossings = CountZeroCrossings(outcome.signRow, spec.size);
}

void ComputeWalshConvolutionMetrics(const WalshCaseSpec& spec, WalshOutcome& outcome)
{
    int32_t naiveConvolution[K_WALSH_MAX_SIZE];
    NaiveXorConvolve(spec.signal, spec.signal, naiveConvolution, spec.size);
    WalshDerived& derived = outcome.derived;
    derived.convolutionSum = SumValues(outcome.convolution, spec.size);
    derived.expectedConvolutionSum = derived.inputSum * derived.inputSum;
    derived.convolutionNaiveMaxError = MaxAbsDiff(outcome.convolution, naiveConvolution, spec.size);
}

void ComputeWalshErrorMetrics(const WalshCaseSpec& spec, WalshOutcome& outcome)
{
    int32_t twice[K_WALSH_MAX_SIZE];
    int32_t scaled[K_WALSH_MAX_SIZE];
    CopyValues(outcome.transform, twice, spec.size);
    FwhtInPlace(twice, spec.size, false);
    ScaleValues(spec.signal, scaled, spec.size, static_cast<int32_t>(spec.size));
    WalshDerived& derived = outcome.derived;
    derived.roundTripMaxError = MaxAbsDiff(spec.signal, outcome.restored, spec.size);
    derived.involutionMaxError = MaxAbsDiff(twice, scaled, spec.size);
    derived.naiveMaxError = MaxAbsDiff(outcome.transform, outcome.naiveTransform, spec.size);
}

void FinalizeWalshChecks(WalshDerived& derived, size_t size)
{
    derived.energyIdentityHolds = derived.transformEnergy == static_cast<int32_t>(size) * derived.inputEnergy;
    derived.naiveEnergyMatches = derived.naiveEnergy == derived.transformEnergy;
    derived.dcMatchesSum = derived.dcCoefficient == derived.inputSum;
    derived.roundTripHolds = derived.roundTripMaxError == K_INT_ZERO;
    derived.involutionHolds = derived.involutionMaxError == K_INT_ZERO;
    derived.convolutionSumHolds = derived.convolutionSum == derived.expectedConvolutionSum;
    derived.matchesNaive = derived.naiveMaxError == K_INT_ZERO;
    derived.convolutionMatchesNaive = derived.convolutionNaiveMaxError == K_INT_ZERO;
    derived.isSane = derived.energyIdentityHolds && derived.naiveEnergyMatches && derived.dcMatchesSum &&
        derived.roundTripHolds && derived.involutionHolds && derived.convolutionSumHolds &&
        derived.matchesNaive && derived.convolutionMatchesNaive;
}

int32_t ResolveWalshResult(WalshOp op, const WalshOutcome& outcome, size_t queryIndex)
{
    if (op == WalshOp::FORWARD_BIN) {
        return outcome.transform[queryIndex];
    }
    if (op == WalshOp::XOR_CONVOLVE) {
        return outcome.convolution[queryIndex];
    }
    return outcome.derived.roundTripMaxError;
}

WalshOutcome SolveWalsh(const WalshCaseSpec& spec)
{
    WalshOutcome outcome;
    ComputeWalshArrays(spec, outcome);
    ComputeWalshSpectralMetrics(spec, outcome);
    ComputeWalshConvolutionMetrics(spec, outcome);
    ComputeWalshErrorMetrics(spec, outcome);
    FinalizeWalshChecks(outcome.derived, spec.size);
    outcome.result = ResolveWalshResult(spec.op, outcome, spec.queryIndex);
    return outcome;
}

// === Result Building ===

void SetWalshIdentityProperties(napi_env env, napi_value result, const WalshDerived& derived)
{
    SetNamedBool(env, result, "energyIdentityHolds", derived.energyIdentityHolds);
    SetNamedBool(env, result, "naiveEnergyMatches", derived.naiveEnergyMatches);
    SetNamedBool(env, result, "dcMatchesSum", derived.dcMatchesSum);
    SetNamedBool(env, result, "roundTripHolds", derived.roundTripHolds);
    SetNamedBool(env, result, "involutionHolds", derived.involutionHolds);
    SetNamedBool(env, result, "convolutionSumHolds", derived.convolutionSumHolds);
    SetNamedBool(env, result, "matchesNaive", derived.matchesNaive);
    SetNamedBool(env, result, "convolutionMatchesNaive", derived.convolutionMatchesNaive);
    SetNamedBool(env, result, "isSane", derived.isSane);
}

void SetWalshDerivedProperties(napi_env env, napi_value result, const WalshDerived& derived)
{
    SetNamedInt32(env, result, "inputSum", derived.inputSum);
    SetNamedInt32(env, result, "inputEnergy", derived.inputEnergy);
    SetNamedInt32(env, result, "transformEnergy", derived.transformEnergy);
    SetNamedInt32(env, result, "naiveEnergy", derived.naiveEnergy);
    SetNamedInt32(env, result, "dcCoefficient", derived.dcCoefficient);
    SetNamedInt32(env, result, "peakMagnitude", derived.peakMagnitude);
    SetNamedInt32(env, result, "roundTripMaxError", derived.roundTripMaxError);
    SetNamedInt32(env, result, "involutionMaxError", derived.involutionMaxError);
    SetNamedInt32(env, result, "convolutionSum", derived.convolutionSum);
    SetNamedInt32(env, result, "expectedConvolutionSum", derived.expectedConvolutionSum);
    SetNamedInt32(env, result, "naiveMaxError", derived.naiveMaxError);
    SetNamedInt32(env, result, "convolutionNaiveMaxError", derived.convolutionNaiveMaxError);
    SetNamedInt32(env, result, "zeroCrossings", derived.zeroCrossings);
    SetNamedInt32(env, result, "peakBin", static_cast<int32_t>(derived.peakBin));
}

bool SetWalshArrayProperty(napi_env env, napi_value result, const char* name, const int32_t values[], size_t size)
{
    napi_value array = BuildIntArray(env, values, size);
    if (array == nullptr) {
        return false;
    }
    return napi_set_named_property(env, result, name, array) == napi_ok;
}

bool SetWalshArrayProperties(napi_env env, napi_value result, const WalshCaseSpec& spec,
    const WalshOutcome& outcome)
{
    if (!SetWalshArrayProperty(env, result, "signal", spec.signal, spec.size)) {
        return false;
    }
    if (!SetWalshArrayProperty(env, result, "transform", outcome.transform, spec.size)) {
        return false;
    }
    if (!SetWalshArrayProperty(env, result, "naiveTransform", outcome.naiveTransform, spec.size)) {
        return false;
    }
    if (!SetWalshArrayProperty(env, result, "restored", outcome.restored, spec.size)) {
        return false;
    }
    if (!SetWalshArrayProperty(env, result, "convolution", outcome.convolution, spec.size)) {
        return false;
    }
    return SetWalshArrayProperty(env, result, "signRow", outcome.signRow, spec.size);
}

napi_value BuildWalshResult(napi_env env, const WalshCaseSpec& spec, const WalshOutcome& outcome)
{
    napi_value result = nullptr;
    NAPI_CALL(env, napi_create_object(env, &result));
    SetNamedString(env, result, "name", spec.name);
    SetNamedString(env, result, "category", K_WALSH_CATEGORY_LABEL);
    SetNamedString(env, result, "domain", K_WALSH_DOMAIN_LABEL);
    SetNamedString(env, result, "op", WalshOpLabel(spec.op));
    SetNamedString(env, result, "description", WalshOpDescription(spec.op));
    SetNamedInt32(env, result, "caseNumber", static_cast<int32_t>(spec.caseNumber));
    SetNamedInt32(env, result, "size", static_cast<int32_t>(spec.size));
    SetNamedInt32(env, result, "queryIndex", static_cast<int32_t>(spec.queryIndex));
    SetNamedInt32(env, result, "result", outcome.result);
    const char* sizeCategory = (spec.size <= K_WALSH_CATEGORY_SMALL_MAX)
        ? K_WALSH_CATEGORY_LABEL_SMALL : K_WALSH_CATEGORY_LABEL_LARGE;
    SetNamedString(env, result, "sizeCategory", sizeCategory);
    SetNamedString(env, result, "difficultyLabel", K_WALSH_DIFFICULTY_LABEL);
    SetWalshDerivedProperties(env, result, outcome.derived);
    SetWalshIdentityProperties(env, result, outcome.derived);
    SetWalshArrayProperties(env, result, spec, outcome);
    return result;
}

// === Test Entry ===

static napi_value RunWalshCase(napi_env env, napi_callback_info info)
{
    void* data = nullptr;
    size_t argc = K_ARGS_ZERO;
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, nullptr, nullptr, &data));
    const size_t caseIndex = GetCaseIndex(data);
    if (caseIndex >= K_WALSH_CASE_COUNT) {
        napi_throw_error(env, nullptr, "invalid walsh case");
        return nullptr;
    }
    const auto spec = GetWalshCaseSpec(caseIndex);
    const WalshOutcome outcome = SolveWalsh(spec);
    return BuildWalshResult(env, spec, outcome);
}

}  // namespace

static napi_value InitWalshSuite(napi_env env, napi_value exports)
{
    std::vector<std::string> exportNames;
    std::vector<napi_property_descriptor> descriptors(K_WALSH_CASE_COUNT);
    exportNames.reserve(K_WALSH_CASE_COUNT);
    for (size_t caseIndex = 0; caseIndex < K_WALSH_CASE_COUNT; caseIndex++) {
        exportNames.emplace_back(BuildIndexedName("testWalshCase", caseIndex + K_FIRST_CASE_NUMBER));
        descriptors[caseIndex] = napi_property_descriptor{exportNames.back().c_str(), nullptr, RunWalshCase,
            nullptr, nullptr, nullptr, napi_default,
            reinterpret_cast<void*>(static_cast<uintptr_t>(caseIndex))};
    }
    NAPI_CALL(env, napi_define_properties(env, exports, descriptors.size(), descriptors.data()));
    return exports;
}

static napi_module g_walshSuiteModule = {
    .nm_version = K_MODULE_VERSION,
    .nm_flags = K_NO_MODULE_FLAGS,
    .nm_filename = nullptr,
    .nm_register_func = InitWalshSuite,
    .nm_modname = "walsh_suite",
    .nm_priv = nullptr,
};

extern "C" __attribute__((constructor)) void RegisterWalshSuiteModule(void)
{
    napi_module_register(&g_walshSuiteModule);
}