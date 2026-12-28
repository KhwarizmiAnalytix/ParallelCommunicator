// SPDX-FileCopyrightText: Copyright (c) Ken Martin, Will Schroeder, Bill Lorensen
// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: BSD-3-Clause

#ifndef parallel_macros_h
#define parallel_macros_h

#include "macros.h"
#include "type_traits.h"

#ifndef SCALAR_TYPE_TRAITS
namespace parallel_communicator
{
// Forward-declare template.  There is no primary template.
template <class T> struct type_traits;

// Define a macro to simplify trait definitions.
#define MACRO_CORE_TYPE_TRAITS(type, name)                                                         \
    template <> struct type_traits<type>                                                           \
    {                                                                                              \
        static const char* sized_name()                                                            \
        {                                                                                          \
            return #name;                                                                          \
        }                                                                                          \
    }

MACRO_CORE_TYPE_TRAITS(float, float32);
MACRO_CORE_TYPE_TRAITS(double, float64);
#if SCALAR_CHAR_IS_SIGNED
MACRO_CORE_TYPE_TRAITS(char, int8);
#else
MACRO_CORE_TYPE_TRAITS(char, uint8);
#endif
MACRO_CORE_TYPE_TRAITS(signed char, int8);
MACRO_CORE_TYPE_TRAITS(unsigned char, uint8);
MACRO_CORE_TYPE_TRAITS(short, int16);
MACRO_CORE_TYPE_TRAITS(unsigned short, uint16);
MACRO_CORE_TYPE_TRAITS(int, int32);
MACRO_CORE_TYPE_TRAITS(unsigned int, uint32);

#if SCALAR_SIZEOF_LONG == 4
#define SCALAR_SIZED_LONG INT32
#define SCALAR_SIZED_UNSIGNED_LONG UINT32
MACRO_CORE_TYPE_TRAITS(long, int32);
MACRO_CORE_TYPE_TRAITS(unsigned long, uint32);
#elif SCALAR_SIZEOF_LONG == 8
MACRO_CORE_TYPE_TRAITS(long, int64);
MACRO_CORE_TYPE_TRAITS(unsigned long, uint64);
#else
#error "Type long is not 4 or 8 bytes in size."
#endif

#if SCALAR_SIZEOF_LONG_LONG == 8
MACRO_CORE_TYPE_TRAITS(long long, int64);
MACRO_CORE_TYPE_TRAITS(unsigned long long, uint64);
#undef SCALAR_LONG_LONG_FORMAT
#else
#error "Type long long is not 8 bytes in size."
#endif

#undef MACRO_CORE_TYPE_TRAITS
}  // namespace parallel_communicator
#endif
//----------------------------------------------------------------------------
// `name` is a member token and `type` is a type. Parentheses make this->(name)
// and (type)* ill-formed.
// NOLINTBEGIN(bugprone-macro-parentheses)
#define MACRO_PARALLEL_SET_OBJECT_BODY(name, type, args)                                           \
    {                                                                                              \
        if (this->name != args)                                                                    \
        {                                                                                          \
            type* tempSGMacroVar = this->name;                                                     \
            this->name           = args;                                                           \
            if (this->name != nullptr)                                                             \
            {                                                                                      \
                this->name->Register(this);                                                        \
            }                                                                                      \
            if (tempSGMacroVar != nullptr)                                                         \
            {                                                                                      \
                tempSGMacroVar->UnRegister(this);                                                  \
            }                                                                                      \
            this->Modified();                                                                      \
        }                                                                                          \
    }

#define MACRO_PARALLEL_CXX_SET_OBJECT(class, funName, varName, type)                               \
    void class ::Set##funName(type* _arg)                                                          \
    {                                                                                              \
        MACRO_PARALLEL_SET_OBJECT_BODY(varName, type, _arg);                                       \
    }

#define MACRO_PARALLEL_GET_OBJECT(name, type)                                                      \
    virtual type* Get##name()                                                                      \
    {                                                                                              \
        return this->name;                                                                         \
    }
// NOLINTEND(bugprone-macro-parentheses)

#define MACRO_PARALLEL_SET_BOOLEAN(name, type)                                                     \
    virtual void name##On()                                                                        \
    {                                                                                              \
        this->Set##name(static_cast<type>(1));                                                     \
    }                                                                                              \
    virtual void name##Off()                                                                       \
    {                                                                                              \
        this->Set##name(static_cast<type>(0));                                                     \
    }

#define MACRO_PARALLEL_CASE_TEMPLATE(typeN, type, call)                                            \
    case typeN:                                                                                    \
    {                                                                                              \
        typedef type scalar_tag;                                                                   \
        call;                                                                                      \
    };                                                                                             \
    break

#define MACRO_PARALLEL_TEMPLATE(call)                                                              \
    MACRO_PARALLEL_CASE_TEMPLATE(SCALAR_DOUBLE, double, call);                                     \
    MACRO_PARALLEL_CASE_TEMPLATE(SCALAR_FLOAT, float, call);                                       \
    MACRO_PARALLEL_CASE_TEMPLATE(SCALAR_LONG_LONG, long long, call);                               \
    MACRO_PARALLEL_CASE_TEMPLATE(SCALAR_UNSIGNED_LONG_LONG, unsigned long long, call);             \
    MACRO_PARALLEL_CASE_TEMPLATE(SCALAR_ID_TYPE, int64_t, call);                                   \
    MACRO_PARALLEL_CASE_TEMPLATE(SCALAR_LONG, long, call);                                         \
    MACRO_PARALLEL_CASE_TEMPLATE(SCALAR_UNSIGNED_LONG, unsigned long, call);                       \
    MACRO_PARALLEL_CASE_TEMPLATE(SCALAR_INT, int, call);                                           \
    MACRO_PARALLEL_CASE_TEMPLATE(SCALAR_UNSIGNED_INT, unsigned int, call);                         \
    MACRO_PARALLEL_CASE_TEMPLATE(SCALAR_SHORT, short, call);                                       \
    MACRO_PARALLEL_CASE_TEMPLATE(SCALAR_UNSIGNED_SHORT, unsigned short, call);                     \
    MACRO_PARALLEL_CASE_TEMPLATE(SCALAR_CHAR, char, call);                                         \
    MACRO_PARALLEL_CASE_TEMPLATE(SCALAR_SIGNED_CHAR, signed char, call);                           \
    MACRO_PARALLEL_CASE_TEMPLATE(SCALAR_UNSIGNED_CHAR, unsigned char, call)

#endif
