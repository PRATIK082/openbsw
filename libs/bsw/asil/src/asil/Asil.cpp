/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include <asil/Asil.h>

namespace asil
{
namespace
{

SchemeInfo const SCHEMES[] = {
    {DecompositionScheme::D_C_A, Asil::D, Asil::C, Asil::A},
    {DecompositionScheme::D_B_B, Asil::D, Asil::B, Asil::B},
    {DecompositionScheme::D_D_QM, Asil::D, Asil::D, Asil::QM},
    {DecompositionScheme::C_B_A, Asil::C, Asil::B, Asil::A},
    {DecompositionScheme::C_C_QM, Asil::C, Asil::C, Asil::QM},
    {DecompositionScheme::B_A_A, Asil::B, Asil::A, Asil::A},
    {DecompositionScheme::B_B_QM, Asil::B, Asil::B, Asil::QM},
    {DecompositionScheme::A_A_QM, Asil::A, Asil::A, Asil::QM},
};

constexpr std::size_t SCHEME_ENTRY_COUNT = sizeof(SCHEMES) / sizeof(SCHEMES[0]);

static_assert(SCHEME_ENTRY_COUNT == SCHEME_COUNT, "scheme table and SCHEME_COUNT differ");

} // namespace

char const* toString(Asil asil) noexcept
{
    switch (asil)
    {
        case Asil::QM: return "QM";
        case Asil::A: return "A";
        case Asil::B: return "B";
        case Asil::C: return "C";
        case Asil::D: return "D";
    }
    return "INVALID";
}

char const* toString(DecompositionScheme scheme) noexcept
{
    switch (scheme)
    {
        case DecompositionScheme::D_C_A: return "D = C + A";
        case DecompositionScheme::D_B_B: return "D = B + B";
        case DecompositionScheme::D_D_QM: return "D = D + QM";
        case DecompositionScheme::C_B_A: return "C = B + A";
        case DecompositionScheme::C_C_QM: return "C = C + QM";
        case DecompositionScheme::B_A_A: return "B = A + A";
        case DecompositionScheme::B_B_QM: return "B = B + QM";
        case DecompositionScheme::A_A_QM: return "A = A + QM";
    }
    return "INVALID";
}

std::size_t getSchemeCount() noexcept { return SCHEME_ENTRY_COUNT; }

SchemeInfo const* getScheme(std::size_t index) noexcept
{
    if (index >= SCHEME_ENTRY_COUNT)
    {
        return nullptr;
    }
    return &SCHEMES[index];
}

SchemeInfo const* findScheme(Asil first, Asil second) noexcept
{
    for (std::size_t i = 0U; i < SCHEME_ENTRY_COUNT; ++i)
    {
        SchemeInfo const& entry = SCHEMES[i];
        if (((entry.first == first) && (entry.second == second))
            || ((entry.first == second) && (entry.second == first)))
        {
            return &entry;
        }
    }
    return nullptr;
}

SchemeInfo const* findScheme(DecompositionScheme scheme) noexcept
{
    for (std::size_t i = 0U; i < SCHEME_ENTRY_COUNT; ++i)
    {
        if (SCHEMES[i].scheme == scheme)
        {
            return &SCHEMES[i];
        }
    }
    return nullptr;
}

bool canDecompose(Asil parent, Asil first, Asil second) noexcept
{
    if (parent == Asil::QM)
    {
        return false;
    }
    SchemeInfo const* const scheme = findScheme(first, second);
    return (scheme != nullptr) && isAtLeast(scheme->parent, parent);
}

Asil attainableAsil(Asil first, Asil second) noexcept
{
    SchemeInfo const* const scheme = findScheme(first, second);
    return (scheme != nullptr) ? scheme->parent : maxAsil(first, second);
}

DecompositionResult validateDecomposition(
    Asil parent, Asil first, Asil second, bool independent) noexcept
{
    DecompositionResult result{};
    SchemeInfo const* const scheme = findScheme(first, second);
    result.attainable = (scheme != nullptr) ? scheme->parent : maxAsil(first, second);

    if ((parent == Asil::QM) || (scheme == nullptr))
    {
        result.status = Result::InvalidScheme;
        return result;
    }
    if (!isAtLeast(scheme->parent, parent))
    {
        result.status = Result::AsilInsufficient;
        return result;
    }
    if (!independent)
    {
        result.status = Result::MissingIndependence;
        return result;
    }
    result.status = Result::Ok;
    return result;
}

} // namespace asil
