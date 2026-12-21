/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

/**
 * \file
 * \ingroup asil
 * \req SYS-MW-014 ASIL decomposition and requirement allocation.
 * \trace TEST: AsilTest (libs/bsw/asil/test)
 */

#pragma once

#include <cstddef>
#include <cstdint>

namespace asil
{

/// Automotive Safety Integrity Level (ISO 26262-1).
/// The numeric values are ordered: QM < A < B < C < D.
enum class Asil : std::uint8_t
{
    QM = 0U,
    A  = 1U,
    B  = 2U,
    C  = 3U,
    D  = 4U
};

/// true if \p asil is a safety integrity level (A..D) and not QM.
constexpr bool isSafetyAsil(Asil asil) noexcept { return asil != Asil::QM; }

/// true if \p asil is at least \p required.
constexpr bool isAtLeast(Asil asil, Asil required) noexcept
{
    return static_cast<std::uint8_t>(asil) >= static_cast<std::uint8_t>(required);
}

/// The higher of the two ASILs.
constexpr Asil maxAsil(Asil first, Asil second) noexcept
{
    return isAtLeast(first, second) ? first : second;
}

/// The lower of the two ASILs.
constexpr Asil minAsil(Asil first, Asil second) noexcept
{
    return isAtLeast(first, second) ? second : first;
}

/// Short name of the ASIL ("QM", "A", "B", "C", "D"), "INVALID" for unknown values.
char const* toString(Asil asil) noexcept;

/// Standard ASIL decomposition schemes (ISO 26262-9).
///
/// The name encodes parent and element ASILs as parent = first + second, e.g.
/// D_C_A is "D = C(D) + A(D)": an element developed for an ASIL D requirement
/// may be split into two independent elements at ASIL C and ASIL A.
enum class DecompositionScheme : std::uint8_t
{
    D_C_A,  ///< D = C + A
    D_B_B,  ///< D = B + B
    D_D_QM, ///< D = D + QM
    C_B_A,  ///< C = B + A
    C_C_QM, ///< C = C + QM
    B_A_A,  ///< B = A + A
    B_B_QM, ///< B = B + QM
    A_A_QM  ///< A = A + QM
};

/// Number of standard decomposition schemes.
static constexpr std::size_t SCHEME_COUNT = 8U;

/// Parent and element ASILs of a standard decomposition scheme.
struct SchemeInfo
{
    DecompositionScheme scheme{DecompositionScheme::D_C_A};
    Asil parent{Asil::D};
    Asil first{Asil::C};
    Asil second{Asil::A};
};

/// Notation of the scheme, e.g. "D = C + A".
char const* toString(DecompositionScheme scheme) noexcept;

/// Number of entries in the standard scheme table.
std::size_t getSchemeCount() noexcept;

/// Scheme table entry at \p index, or nullptr if \p index is out of range.
SchemeInfo const* getScheme(std::size_t index) noexcept;

/// Scheme matching the element ASILs (order does not matter), or nullptr.
SchemeInfo const* findScheme(Asil first, Asil second) noexcept;

/// Table entry of \p scheme, or nullptr if \p scheme is not a known value.
SchemeInfo const* findScheme(DecompositionScheme scheme) noexcept;

/// Outcome of validateDecomposition().
enum class Result : std::uint8_t
{
    Ok,
    InvalidScheme,
    MissingIndependence,
    AsilInsufficient
};

/// Result of a decomposition validation.
struct DecompositionResult
{
    Result status{Result::InvalidScheme};
    /// Effective ASIL jointly attainable by the two elements.
    Asil attainable{Asil::QM};

    bool isOk() const noexcept { return status == Result::Ok; }
};

/// true if (first, second) can decompose \p parent.
///
/// The element order does not matter. A parent at QM cannot be decomposed.
/// A pair that attains more than \p parent (e.g. B + B for a C requirement) is
/// accepted because the resulting ASIL is at least the required one.
bool canDecompose(Asil parent, Asil first, Asil second) noexcept;

/// Effective ASIL jointly attainable by two independent elements.
///
/// Returns the parent ASIL of the matching standard scheme, or maxAsil(first,
/// second) if the pair does not correspond to a scheme.
Asil attainableAsil(Asil first, Asil second) noexcept;

/// Validate that (first, second) decomposes \p parent.
///
/// \param parent      ASIL of the requirement to decompose.
/// \param first       ASIL of the first element.
/// \param second      ASIL of the second element.
/// \param independent true if the two elements are independent per ISO 26262-9.
///
/// Checks are applied in this order:
/// 1. InvalidScheme: \p parent is QM, or the pair is not a standard scheme.
/// 2. AsilInsufficient: the pair is a scheme but attains less than \p parent.
/// 3. MissingIndependence: the pair attains \p parent but is not independent.
DecompositionResult validateDecomposition(
    Asil parent, Asil first, Asil second, bool independent) noexcept;

} // namespace asil
