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

// This suite exercises LEB128 variable-length integer encoding in both its
// unsigned and signed forms, plus the zigzag mapping that lets a signed value
// reuse the unsigned encoder. Every case verifies an exact encode/decode round
// trip, checks the byte count against the closed-form bit-width formula, and
// re-runs the round trip over a fixed table of encoding boundary values.
// Malformed streams (truncated and overlong) must be rejected by the decoders.

namespace {

// === Constants ===

// --- Argument Counts ---
constexpr size_t K_ARGS_ZERO = 0;

// --- Case Count ---
constexpr size_t K_VARINT_CASE_COUNT = 24;
constexpr size_t K_FIRST_CASE_NUMBER = 1;
constexpr int K_CASE_NUMBER_WIDTH = 2;

// --- Op Cycle ---
constexpr size_t K_VARINT_OP_CYCLE = 4;
constexpr size_t K_VARINT_OP_INDEX_BYTE_COUNT = 0;
constexpr size_t K_VARINT_OP_INDEX_DECODE = 1;
constexpr size_t K_VARINT_OP_INDEX_ZIGZAG = 2;
constexpr size_t K_VARINT_OP_INDEX_BIT_WIDTH = 3;

// --- Value Generation ---
constexpr int64_t K_VALUE_MIX = 7919;
constexpr size_t K_VALUE_SIGN_CYCLE = 3;
constexpr int64_t K_VALUE_ZERO = 0;
constexpr int64_t K_VALUE_ONE = 1;
constexpr int64_t K_VALUE_MINUS_ONE = -1;
constexpr uint64_t K_U64_ZERO = 0;
constexpr uint64_t K_U64_ONE = 1;
constexpr size_t K_SIZE_ONE = 1;

// --- LEB128 Bit Layout ---
constexpr size_t K_VARINT_MAX_BYTES = 10;
constexpr int32_t K_GROUP_BITS = 7;
constexpr size_t K_BITS_IN_I64 = 64;
constexpr uint8_t K_PAYLOAD_MASK = 0x7F;
constexpr uint8_t K_CONTINUE_BIT = 0x80;
constexpr uint8_t K_GROUP_SIGN_BIT = 0x40;
constexpr uint8_t K_MALFORMED_BYTE = 0xFF;
constexpr int32_t K_SHIFT_ONE = 1;
constexpr int32_t K_SHIFT_SIXTY_THREE = 63;
constexpr int32_t K_FIXED_WIDTH_BYTES = 4;

// --- Malformed Stream Fixtures ---
constexpr size_t K_VARINT_INVALID_STREAM_COUNT = 3;

// --- Boundary Table ---
constexpr size_t K_VARINT_BOUNDARY_COUNT = 10;
constexpr int64_t K_VARINT_BOUNDARIES[K_VARINT_BOUNDARY_COUNT] = {
    0, 1, 127, 128, 16383, 16384, 2097151, 2097152, 268435455, 268435456,
};

// --- Byte Count Category ---
constexpr size_t K_VARINT_COMPACT_MAX_BYTES = 2;
const char* const K_VARINT_CATEGORY_LABEL_COMPACT = "compact";
const char* const K_VARINT_CATEGORY_LABEL_WIDE = "wide";
const char* const K_VARINT_DIFFICULTY_LABEL = "linear_in_bytes";
const char* const K_VARINT_SIGN_LABEL_NEGATIVE = "negative";
const char* const K_VARINT_SIGN_LABEL_NON_NEGATIVE = "non_negative";

// --- Op Labels ---
const char* const K_VARINT_OP_LABEL_BYTE_COUNT = "ENCODE_BYTE_COUNT";
const char* const K_VARINT_OP_LABEL_DECODE = "DECODE_VALUE";
const char* const K_VARINT_OP_LABEL_ZIGZAG = "ZIGZAG_MAP";
const char* const K_VARINT_OP_LABEL_BIT_WIDTH = "BIT_WIDTH";

// --- Op Descriptions ---
const char* const K_VARINT_OP_DESC_BYTE_COUNT = "unsigned LEB128 byte count for the case magnitude";
const char* const K_VARINT_OP_DESC_DECODE = "value recovered by signed LEB128 decoding";
const char* const K_VARINT_OP_DESC_ZIGZAG = "zigzag mapped unsigned representation of the case value";
const char* const K_VARINT_OP_DESC_BIT_WIDTH = "significant bit width of the case magnitude";

// --- Domain & Category Labels ---
const char* const K_VARINT_DOMAIN_LABEL = "integer_encoding";
const char* const K_VARINT_CATEGORY_LABEL = "leb128";

// --- Module Configuration ---
constexpr uint32_t K_MODULE_VERSION = 1;
constexpr uint32_t K_NO_MODULE_FLAGS = 0;

// === CaseSpec ===

enum class VarintOp {
    ENCODE_BYTE_COUNT,
    DECODE_VALUE,
    ZIGZAG_MAP,
    BIT_WIDTH,
};

struct VarintCaseSpec {
    std::string name;
    VarintOp op;
    size_t caseNumber;
    int64_t value;
    bool isNegative;
};

struct VarintDerived {
    int64_t decodedUnsigned;
    int64_t decodedSigned;
    int64_t zigzagValue;
    int64_t zigzagDecoded;
    int64_t boundaryMaxError;
    int32_t savedBytes;
    int32_t zigzagByteDelta;
    size_t unsignedByteCount;
    size_t signedByteCount;
    size_t zigzagByteCount;
    size_t expectedByteCount;
    size_t bitWidth;
    bool unsignedRoundTripHolds;
    bool signedRoundTripHolds;
    bool zigzagRoundTripHolds;
    bool byteCountMatchesFormula;
    bool boundaryRoundTripHolds;
    bool boundaryByteCountsMatch;
    bool zigzagIsNonNegative;
    bool malformedStreamsRejected;
    bool isSane;
};

struct VarintOutcome {
    int64_t result;
    uint8_t unsignedBytes[K_VARINT_MAX_BYTES];
    uint8_t signedBytes[K_VARINT_MAX_BYTES];
    uint8_t zigzagBytes[K_VARINT_MAX_BYTES];
    uint8_t boundaryByteCounts[K_VARINT_BOUNDARY_COUNT];
    VarintDerived derived;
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

VarintOp ResolveVarintOp(size_t caseNumber)
{
    const size_t cycle = caseNumber % K_VARINT_OP_CYCLE;
    if (cycle == K_VARINT_OP_INDEX_BYTE_COUNT) {
        return VarintOp::ENCODE_BYTE_COUNT;
    }
    if (cycle == K_VARINT_OP_INDEX_DECODE) {
        return VarintOp::DECODE_VALUE;
    }
    if (cycle == K_VARINT_OP_INDEX_ZIGZAG) {
        return VarintOp::ZIGZAG_MAP;
    }
    return VarintOp::BIT_WIDTH;
}

VarintCaseSpec GetVarintCaseSpec(size_t caseIndex)
{
    const size_t caseNumber = caseIndex + K_FIRST_CASE_NUMBER;
    VarintCaseSpec spec;
    spec.name = BuildIndexedName("varintCase", caseNumber);
    spec.caseNumber = caseNumber;
    spec.op = ResolveVarintOp(caseNumber);
    spec.isNegative = (caseNumber % K_VALUE_SIGN_CYCLE) == 0;
    const int64_t magnitude = static_cast<int64_t>(caseNumber * caseNumber) * K_VALUE_MIX;
    spec.value = spec.isNegative ? -magnitude : magnitude;
    return spec;
}

const char* VarintOpLabel(VarintOp op)
{
    if (op == VarintOp::ENCODE_BYTE_COUNT) {
        return K_VARINT_OP_LABEL_BYTE_COUNT;
    }
    if (op == VarintOp::DECODE_VALUE) {
        return K_VARINT_OP_LABEL_DECODE;
    }
    if (op == VarintOp::ZIGZAG_MAP) {
        return K_VARINT_OP_LABEL_ZIGZAG;
    }
    return K_VARINT_OP_LABEL_BIT_WIDTH;
}

const char* VarintOpDescription(VarintOp op)
{
    if (op == VarintOp::ENCODE_BYTE_COUNT) {
        return K_VARINT_OP_DESC_BYTE_COUNT;
    }
    if (op == VarintOp::DECODE_VALUE) {
        return K_VARINT_OP_DESC_DECODE;
    }
    if (op == VarintOp::ZIGZAG_MAP) {
        return K_VARINT_OP_DESC_ZIGZAG;
    }
    return K_VARINT_OP_DESC_BIT_WIDTH;
}

uint64_t MagnitudeOf(int64_t value)
{
    return static_cast<uint64_t>(value < K_VALUE_ZERO ? -value : value);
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

bool SetNamedByteArray(napi_env env, napi_value object, const char* name, const uint8_t bytes[], size_t count)
{
    napi_value array = nullptr;
    NAPI_CALL_BASE(env, napi_create_array_with_length(env, count, &array), false);
    for (size_t i = 0; i < count; i++) {
        napi_value element = nullptr;
        NAPI_CALL_BASE(env, napi_create_int32(env, static_cast<int32_t>(bytes[i]), &element), false);
        NAPI_CALL_BASE(env, napi_set_element(env, array, static_cast<uint32_t>(i), element), false);
    }
    return napi_set_named_property(env, object, name, array) == napi_ok;
}

// === Helpers: Bit Width ===

size_t BitWidth64(uint64_t value)
{
    size_t bits = 0;
    uint64_t remaining = value;
    while (remaining != K_U64_ZERO) {
        remaining >>= K_SHIFT_ONE;
        bits++;
    }
    return bits;
}

size_t ExpectedUnsignedBytes(uint64_t value)
{
    const size_t bits = BitWidth64(value);
    const size_t groupBits = static_cast<size_t>(K_GROUP_BITS);
    const size_t groups = bits / groupBits;
    const bool hasTail = (bits % groupBits) != 0;
    const size_t counted = hasTail ? groups + K_SIZE_ONE : groups;
    return (counted == 0) ? K_SIZE_ONE : counted;
}

// === Helpers: Unsigned LEB128 ===

size_t EncodeUnsigned(uint64_t value, uint8_t output[])
{
    size_t count = 0;
    uint64_t remaining = value;
    do {
        uint8_t group = static_cast<uint8_t>(remaining & K_PAYLOAD_MASK);
        remaining >>= K_GROUP_BITS;
        if (remaining != K_U64_ZERO) {
            group |= K_CONTINUE_BIT;
        }
        output[count] = group;
        count++;
    } while (remaining != K_U64_ZERO);
    return count;
}

bool DecodeUnsigned(const uint8_t bytes[], size_t count, uint64_t* value)
{
    uint64_t result = K_U64_ZERO;
    size_t shift = 0;
    for (size_t i = 0; i < count; i++) {
        if (shift >= K_BITS_IN_I64) {
            return false;
        }
        const uint64_t payload = static_cast<uint64_t>(bytes[i] & K_PAYLOAD_MASK);
        result |= payload << shift;
        if ((bytes[i] & K_CONTINUE_BIT) == 0) {
            *value = result;
            return true;
        }
        shift += static_cast<size_t>(K_GROUP_BITS);
    }
    return false;
}

// === Helpers: Signed LEB128 ===

size_t EncodeSigned(int64_t value, uint8_t output[])
{
    size_t count = 0;
    int64_t remaining = value;
    bool more = true;
    while (more) {
        uint8_t group = static_cast<uint8_t>(remaining & K_PAYLOAD_MASK);
        remaining >>= K_GROUP_BITS;
        const bool signSet = (group & K_GROUP_SIGN_BIT) != 0;
        const bool donePositive = (remaining == K_VALUE_ZERO) && !signSet;
        const bool doneNegative = (remaining == K_VALUE_MINUS_ONE) && signSet;
        more = !(donePositive || doneNegative);
        if (more) {
            group |= K_CONTINUE_BIT;
        }
        output[count] = group;
        count++;
    }
    return count;
}

bool DecodeSigned(const uint8_t bytes[], size_t count, int64_t* value)
{
    int64_t result = K_VALUE_ZERO;
    size_t shift = 0;
    for (size_t i = 0; i < count; i++) {
        if (shift >= K_BITS_IN_I64) {
            return false;
        }
        const uint64_t payload = static_cast<uint64_t>(bytes[i] & K_PAYLOAD_MASK);
        const uint64_t accumulated = static_cast<uint64_t>(result) | (payload << shift);
        result = static_cast<int64_t>(accumulated);
        shift += static_cast<size_t>(K_GROUP_BITS);
        if ((bytes[i] & K_CONTINUE_BIT) == 0) {
            const bool needsSignExtend = (bytes[i] & K_GROUP_SIGN_BIT) != 0;
            if (needsSignExtend && shift < static_cast<size_t>(K_SHIFT_SIXTY_THREE)) {
                result -= K_VALUE_ONE << shift;
            }
            *value = result;
            return true;
        }
    }
    return false;
}

// === Helpers: Zigzag Mapping ===

uint64_t ZigzagEncode(int64_t value)
{
    const uint64_t bits = static_cast<uint64_t>(value);
    const uint64_t signMask = static_cast<uint64_t>(value >> K_SHIFT_SIXTY_THREE);
    return (bits << K_SHIFT_ONE) ^ signMask;
}

int64_t ZigzagDecode(uint64_t value)
{
    const uint64_t halved = value >> K_SHIFT_ONE;
    const uint64_t lowBit = value & K_U64_ONE;
    const uint64_t mask = K_U64_ZERO - lowBit;
    return static_cast<int64_t>(halved ^ mask);
}

// === Helpers: Boundary Table Verification ===

int64_t VerifyBoundaryRoundTrips()
{
    int64_t worst = K_VALUE_ZERO;
    for (size_t i = 0; i < K_VARINT_BOUNDARY_COUNT; i++) {
        const int64_t original = K_VARINT_BOUNDARIES[i];
        uint8_t bytes[K_VARINT_MAX_BYTES];
        const size_t count = EncodeSigned(original, bytes);
        int64_t decoded = K_VALUE_ZERO;
        if (!DecodeSigned(bytes, count, &decoded)) {
            return K_VALUE_ONE;
        }
        const int64_t diff = (decoded > original) ? decoded - original : original - decoded;
        if (diff > worst) {
            worst = diff;
        }
    }
    return worst;
}

bool VerifyBoundaryByteCounts(uint8_t counts[])
{
    bool allMatch = true;
    for (size_t i = 0; i < K_VARINT_BOUNDARY_COUNT; i++) {
        const uint64_t magnitude = MagnitudeOf(K_VARINT_BOUNDARIES[i]);
        uint8_t bytes[K_VARINT_MAX_BYTES];
        const size_t count = EncodeUnsigned(magnitude, bytes);
        counts[i] = static_cast<uint8_t>(count);
        if (count != ExpectedUnsignedBytes(magnitude)) {
            allMatch = false;
        }
    }
    return allMatch;
}

// === Helpers: Malformed Stream Rejection ===

bool VerifyMalformedStreams()
{
    uint8_t truncatedUnsigned[K_VARINT_MAX_BYTES] = {K_MALFORMED_BYTE};
    uint8_t truncatedSigned[K_VARINT_MAX_BYTES] = {K_MALFORMED_BYTE};
    uint8_t overlong[K_VARINT_MAX_BYTES];
    for (size_t i = 0; i < K_VARINT_MAX_BYTES; i++) {
        overlong[i] = K_MALFORMED_BYTE;
    }
    uint64_t unsignedSink = K_U64_ZERO;
    int64_t signedSink = K_VALUE_ZERO;
    size_t rejected = 0;
    if (!DecodeUnsigned(truncatedUnsigned, K_SIZE_ONE, &unsignedSink)) {
        rejected++;
    }
    if (!DecodeSigned(truncatedSigned, K_SIZE_ONE, &signedSink)) {
        rejected++;
    }
    if (!DecodeUnsigned(overlong, K_VARINT_MAX_BYTES, &unsignedSink)) {
        rejected++;
    }
    return rejected == K_VARINT_INVALID_STREAM_COUNT;
}

// === Helpers: Derived Metrics ===

void ComputeVarintEncodings(const VarintCaseSpec& spec, VarintOutcome& outcome)
{
    const uint64_t magnitude = MagnitudeOf(spec.value);
    VarintDerived& derived = outcome.derived;
    derived.unsignedByteCount = EncodeUnsigned(magnitude, outcome.unsignedBytes);
    derived.signedByteCount = EncodeSigned(spec.value, outcome.signedBytes);
    derived.zigzagValue = static_cast<int64_t>(ZigzagEncode(spec.value));
    derived.zigzagByteCount = EncodeUnsigned(ZigzagEncode(spec.value), outcome.zigzagBytes);
    derived.expectedByteCount = ExpectedUnsignedBytes(magnitude);
    derived.bitWidth = BitWidth64(magnitude);
    derived.savedBytes = K_FIXED_WIDTH_BYTES - static_cast<int32_t>(derived.unsignedByteCount);
    derived.zigzagByteDelta =
        static_cast<int32_t>(derived.signedByteCount) - static_cast<int32_t>(derived.zigzagByteCount);
}

void ComputeVarintDecodings(const VarintCaseSpec& spec, VarintOutcome& outcome)
{
    uint64_t unsignedDecoded = K_U64_ZERO;
    int64_t signedDecoded = K_VALUE_ZERO;
    VarintDerived& derived = outcome.derived;
    DecodeUnsigned(outcome.unsignedBytes, derived.unsignedByteCount, &unsignedDecoded);
    DecodeSigned(outcome.signedBytes, derived.signedByteCount, &signedDecoded);
    derived.decodedUnsigned = static_cast<int64_t>(unsignedDecoded);
    derived.decodedSigned = signedDecoded;
    derived.zigzagDecoded = ZigzagDecode(ZigzagEncode(spec.value));
    derived.boundaryMaxError = VerifyBoundaryRoundTrips();
    derived.boundaryByteCountsMatch = VerifyBoundaryByteCounts(outcome.boundaryByteCounts);
    derived.malformedStreamsRejected = VerifyMalformedStreams();
}

void FinalizeVarintChecks(const VarintCaseSpec& spec, VarintDerived& derived)
{
    derived.unsignedRoundTripHolds = derived.decodedUnsigned == static_cast<int64_t>(MagnitudeOf(spec.value));
    derived.signedRoundTripHolds = derived.decodedSigned == spec.value;
    derived.zigzagRoundTripHolds = derived.zigzagDecoded == spec.value;
    derived.byteCountMatchesFormula = derived.unsignedByteCount == derived.expectedByteCount;
    derived.boundaryRoundTripHolds = derived.boundaryMaxError == K_VALUE_ZERO;
    derived.zigzagIsNonNegative = derived.zigzagValue >= K_VALUE_ZERO;
    derived.isSane = derived.unsignedRoundTripHolds && derived.signedRoundTripHolds &&
        derived.zigzagRoundTripHolds && derived.byteCountMatchesFormula && derived.boundaryRoundTripHolds &&
        derived.boundaryByteCountsMatch && derived.zigzagIsNonNegative && derived.malformedStreamsRejected;
}

int64_t ResolveVarintResult(VarintOp op, const VarintOutcome& outcome)
{
    if (op == VarintOp::ENCODE_BYTE_COUNT) {
        return static_cast<int64_t>(outcome.derived.unsignedByteCount);
    }
    if (op == VarintOp::DECODE_VALUE) {
        return outcome.derived.decodedSigned;
    }
    if (op == VarintOp::ZIGZAG_MAP) {
        return outcome.derived.zigzagValue;
    }
    return static_cast<int64_t>(outcome.derived.bitWidth);
}

VarintOutcome SolveVarint(const VarintCaseSpec& spec)
{
    VarintOutcome outcome;
    ComputeVarintEncodings(spec, outcome);
    ComputeVarintDecodings(spec, outcome);
    FinalizeVarintChecks(spec, outcome.derived);
    outcome.result = ResolveVarintResult(spec.op, outcome);
    return outcome;
}

// === Result Building ===

void SetVarintMetricProperties(napi_env env, napi_value result, const VarintDerived& derived)
{
    SetNamedInt32(env, result, "decodedUnsigned", static_cast<int32_t>(derived.decodedUnsigned));
    SetNamedInt32(env, result, "decodedSigned", static_cast<int32_t>(derived.decodedSigned));
    SetNamedInt32(env, result, "zigzagValue", static_cast<int32_t>(derived.zigzagValue));
    SetNamedInt32(env, result, "zigzagDecoded", static_cast<int32_t>(derived.zigzagDecoded));
    SetNamedInt32(env, result, "boundaryMaxError", static_cast<int32_t>(derived.boundaryMaxError));
    SetNamedInt32(env, result, "savedBytes", derived.savedBytes);
    SetNamedInt32(env, result, "zigzagByteDelta", derived.zigzagByteDelta);
    SetNamedInt32(env, result, "unsignedByteCount", static_cast<int32_t>(derived.unsignedByteCount));
    SetNamedInt32(env, result, "signedByteCount", static_cast<int32_t>(derived.signedByteCount));
    SetNamedInt32(env, result, "zigzagByteCount", static_cast<int32_t>(derived.zigzagByteCount));
    SetNamedInt32(env, result, "expectedByteCount", static_cast<int32_t>(derived.expectedByteCount));
    SetNamedInt32(env, result, "bitWidth", static_cast<int32_t>(derived.bitWidth));
}

void SetVarintCheckProperties(napi_env env, napi_value result, const VarintDerived& derived)
{
    SetNamedBool(env, result, "unsignedRoundTripHolds", derived.unsignedRoundTripHolds);
    SetNamedBool(env, result, "signedRoundTripHolds", derived.signedRoundTripHolds);
    SetNamedBool(env, result, "zigzagRoundTripHolds", derived.zigzagRoundTripHolds);
    SetNamedBool(env, result, "byteCountMatchesFormula", derived.byteCountMatchesFormula);
    SetNamedBool(env, result, "boundaryRoundTripHolds", derived.boundaryRoundTripHolds);
    SetNamedBool(env, result, "boundaryByteCountsMatch", derived.boundaryByteCountsMatch);
    SetNamedBool(env, result, "zigzagIsNonNegative", derived.zigzagIsNonNegative);
    SetNamedBool(env, result, "malformedStreamsRejected", derived.malformedStreamsRejected);
    SetNamedBool(env, result, "isSane", derived.isSane);
}

void SetVarintHeaderProperties(napi_env env, napi_value result, const VarintCaseSpec& spec,
    const VarintOutcome& outcome)
{
    SetNamedString(env, result, "name", spec.name);
    SetNamedString(env, result, "category", K_VARINT_CATEGORY_LABEL);
    SetNamedString(env, result, "domain", K_VARINT_DOMAIN_LABEL);
    SetNamedString(env, result, "op", VarintOpLabel(spec.op));
    SetNamedString(env, result, "description", VarintOpDescription(spec.op));
    SetNamedInt32(env, result, "caseNumber", static_cast<int32_t>(spec.caseNumber));
    SetNamedInt32(env, result, "value", static_cast<int32_t>(spec.value));
    SetNamedInt32(env, result, "result", static_cast<int32_t>(outcome.result));
    SetNamedString(env, result, "signLabel",
        spec.isNegative ? K_VARINT_SIGN_LABEL_NEGATIVE : K_VARINT_SIGN_LABEL_NON_NEGATIVE);
    const char* byteCategory = (outcome.derived.unsignedByteCount <= K_VARINT_COMPACT_MAX_BYTES)
        ? K_VARINT_CATEGORY_LABEL_COMPACT : K_VARINT_CATEGORY_LABEL_WIDE;
    SetNamedString(env, result, "byteCategory", byteCategory);
    SetNamedString(env, result, "difficultyLabel", K_VARINT_DIFFICULTY_LABEL);
}

napi_value BuildVarintResult(napi_env env, const VarintCaseSpec& spec, const VarintOutcome& outcome)
{
    napi_value result = nullptr;
    NAPI_CALL(env, napi_create_object(env, &result));
    SetVarintHeaderProperties(env, result, spec, outcome);
    SetVarintMetricProperties(env, result, outcome.derived);
    SetVarintCheckProperties(env, result, outcome.derived);
    SetNamedByteArray(env, result, "unsignedBytes", outcome.unsignedBytes, outcome.derived.unsignedByteCount);
    SetNamedByteArray(env, result, "signedBytes", outcome.signedBytes, outcome.derived.signedByteCount);
    SetNamedByteArray(env, result, "zigzagBytes", outcome.zigzagBytes, outcome.derived.zigzagByteCount);
    SetNamedByteArray(env, result, "boundaryByteCounts", outcome.boundaryByteCounts, K_VARINT_BOUNDARY_COUNT);
    return result;
}

// === Test Entry ===

static napi_value RunVarintCase(napi_env env, napi_callback_info info)
{
    void* data = nullptr;
    size_t argc = K_ARGS_ZERO;
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, nullptr, nullptr, &data));
    const size_t caseIndex = GetCaseIndex(data);
    if (caseIndex >= K_VARINT_CASE_COUNT) {
        napi_throw_error(env, nullptr, "invalid varint case");
        return nullptr;
    }
    const auto spec = GetVarintCaseSpec(caseIndex);
    const VarintOutcome outcome = SolveVarint(spec);
    return BuildVarintResult(env, spec, outcome);
}

}  // namespace

static napi_value InitVarintSuite(napi_env env, napi_value exports)
{
    std::vector<std::string> exportNames;
    std::vector<napi_property_descriptor> descriptors(K_VARINT_CASE_COUNT);
    exportNames.reserve(K_VARINT_CASE_COUNT);
    for (size_t caseIndex = 0; caseIndex < K_VARINT_CASE_COUNT; caseIndex++) {
        exportNames.emplace_back(BuildIndexedName("testVarintCase", caseIndex + K_FIRST_CASE_NUMBER));
        descriptors[caseIndex] = napi_property_descriptor{exportNames.back().c_str(), nullptr, RunVarintCase,
            nullptr, nullptr, nullptr, napi_default,
            reinterpret_cast<void*>(static_cast<uintptr_t>(caseIndex))};
    }
    NAPI_CALL(env, napi_define_properties(env, exports, descriptors.size(), descriptors.data()));
    return exports;
}

static napi_module g_varintSuiteModule = {
    .nm_version = K_MODULE_VERSION,
    .nm_flags = K_NO_MODULE_FLAGS,
    .nm_filename = nullptr,
    .nm_register_func = InitVarintSuite,
    .nm_modname = "varint_suite",
    .nm_priv = nullptr,
};

extern "C" __attribute__((constructor)) void RegisterVarintSuiteModule(void)
{
    napi_module_register(&g_varintSuiteModule);
}