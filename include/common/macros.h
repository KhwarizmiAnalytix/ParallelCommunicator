// SPDX-FileCopyrightText: Copyright (c) Ken Martin, Will Schroeder, Bill Lorensen
// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: BSD-3-Clause

#ifndef macros_h
#define macros_h

#include <cstring>
#include <iostream>
#include <sstream>
#include <stdexcept>

// Scalar type tags used by the communicator switches. Values are unique and
// stable inside this package.
#define SCALAR_VOID 0
#define SCALAR_BIT 1
#define SCALAR_CHAR 2
#define SCALAR_UNSIGNED_CHAR 3
#define SCALAR_SHORT 4
#define SCALAR_UNSIGNED_SHORT 5
#define SCALAR_INT 6
#define SCALAR_UNSIGNED_INT 7
#define SCALAR_LONG 8
#define SCALAR_UNSIGNED_LONG 9
#define SCALAR_FLOAT 10
#define SCALAR_DOUBLE 11
#define SCALAR_ID_TYPE 12
#define SCALAR_STRING 13
#define SCALAR_SIGNED_CHAR 15
#define SCALAR_LONG_LONG 16
#define SCALAR_UNSIGNED_LONG_LONG 17

#define DATA_OBJECT 30
#define DATA_SET 31
#define DATA_IMAGE 32
#define DATA_RECTILINEAR_GRID 33
#define DATA_STRUCTURED_GRID 34
#define DATA_STRUCTURED_POINTS 35
#define DATA_POLY 36
#define DATA_UNSTRUCTURED_GRID 37
#define DATA_UNIFORM_GRID 38
#define DATA_POINT_SET 39
#define DATA_GENERIC 40
#define DATA_COMPOSITE 41
#define DATA_MULTIBLOCK 42
#define DATA_MULTIGROUP 43
#define DATA_HIERARCHICAL 44
#define DATA_HIERARCHICAL_BOX 45
#define DATA_OVERLAPPING_AMR 46
#define DATA_UNIFORM_GRID_AMR 47
#define DATA_TABLE 48
#define DATA_TREE 49
#define DATA_DIRECTED_GRAPH 50
#define DATA_UNDIRECTED_GRAPH 51
#define DATA_HYPER_OCTREE 52
#define DATA_PIECEWISE_FUNCTION 53
#define EXTENT_3D 54

#if defined(_WIN32)
#define SCALAR_SIZEOF_LONG 4
#else
#define SCALAR_SIZEOF_LONG 8
#endif
#define SCALAR_SIZEOF_LONG_LONG 8
#define SCALAR_CHAR_IS_SIGNED 1
#define SCALAR_LONG_LONG_FORMAT "ll"
// Annotation for wrapped-language size hints; a no-op in C++. Variadic
// because call sites pass either an element count or (array, count).
#define MACRO_SIZEHINT(...)

#if SCALAR_SIZEOF_LONG == 4
#define SCALAR_SIZED_LONG INT32
#define SCALAR_SIZED_UNSIGNED_LONG UINT32
#elif SCALAR_SIZEOF_LONG == 8
#define SCALAR_SIZED_LONG INT64
#define SCALAR_SIZED_UNSIGNED_LONG UINT64
#endif

#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
#define HOST_BIG_ENDIAN
#endif

#define MACRO_DELETE_CLASS(class_name)                                                             \
    class_name(const class_name&)     = delete;                                                    \
    void operator=(const class_name&) = delete

#define MACRO_UNUSED(parameter) parameter [[maybe_unused]]

// `message` is a << chain. Parentheses would reject MACRO_THROW(text << value).
// NOLINTBEGIN(bugprone-macro-parentheses)
#define MACRO_THROW(message)                                                                       \
    do                                                                                             \
    {                                                                                              \
        std::ostringstream throw_stream;                                                           \
        throw_stream << message;                                                                   \
        throw std::runtime_error(throw_stream.str());                                              \
    } while (0)

#define MACRO_LOG_WARNING(message)                                                                 \
    do                                                                                             \
    {                                                                                              \
        std::ostringstream warning_stream;                                                         \
        warning_stream << message;                                                                 \
        std::cerr << warning_stream.str() << '\n';                                                 \
    } while (0)
// NOLINTEND(bugprone-macro-parentheses)

#define MACRO_CHECK_DEBUG(message) MACRO_LOG_WARNING(message)
#define MACRO_LOG(level, message)                                                                  \
    do                                                                                             \
    {                                                                                              \
        std::ostringstream log_stream;                                                             \
        log_stream         message;                                                                \
        std::cerr << log_stream.str() << '\n';                                                     \
    } while (0)
#define MACRO_LOG_INFO(message) MACRO_LOG_WARNING(message)
#define MACRO_LOGF(...) ((void)0)

#define MACRO_CORE_SET(name, type)                                                                 \
    virtual void Set##name(type _arg)                                                              \
    {                                                                                              \
        if (this->name != _arg)                                                                    \
        {                                                                                          \
            this->name = _arg;                                                                     \
            this->Modified();                                                                      \
        }                                                                                          \
    }

#define MACRO_CORE_GET(name, type)                                                                 \
    virtual type Get##name()                                                                       \
    {                                                                                              \
        return this->name;                                                                         \
    }

#define MACRO_CORE_SET_CLAMP(name, type, min_value, max_value)                                     \
    virtual void Set##name(type _arg)                                                              \
    {                                                                                              \
        type _clamped = _arg;                                                                      \
        if (_clamped < static_cast<type>(min_value))                                               \
        {                                                                                          \
            _clamped = static_cast<type>(min_value);                                               \
        }                                                                                          \
        else if (_clamped > static_cast<type>(max_value))                                          \
        {                                                                                          \
            _clamped = static_cast<type>(max_value);                                               \
        }                                                                                          \
        if (this->name != _clamped)                                                                \
        {                                                                                          \
            this->name = _clamped;                                                                 \
            this->Modified();                                                                      \
        }                                                                                          \
    }

// Reference count, New()/Delete(), and the IsA() root for a class that does
// not inherit another process type. delete this is safe when the destructor
// is virtual.
#define MACRO_OBJECT_LIFETIME(this_class)                                                          \
    void Register(void*)                                                                           \
    {                                                                                              \
        ++reference_count_;                                                                        \
    }                                                                                              \
    void UnRegister(void*)                                                                         \
    {                                                                                              \
        if (--reference_count_ <= 0)                                                               \
        {                                                                                          \
            reference_count_ = 0;                                                                  \
            delete this;                                                                           \
        }                                                                                          \
    }                                                                                              \
    void Delete()                                                                                  \
    {                                                                                              \
        this->UnRegister(nullptr);                                                                 \
    }                                                                                              \
    virtual const char* GetClassName() const                                                       \
    {                                                                                              \
        return #this_class;                                                                        \
    }                                                                                              \
    virtual int IsA(const char* name)                                                              \
    {                                                                                              \
        return std::strcmp(name, #this_class) == 0;                                                \
    }                                                                                              \
    void Modified() {}                                                                             \
    int  reference_count_ = 1

#define MACRO_CORE_TYPE_BASE(this_class, super_class)                                              \
    using Superclass = super_class;                                                                \
    const char* GetClassName() const override                                                      \
    {                                                                                              \
        return #this_class;                                                                        \
    }                                                                                              \
    int IsA(const char* name) override                                                             \
    {                                                                                              \
        return std::strcmp(name, #this_class) == 0 || Superclass::IsA(name);                       \
    }                                                                                              \
    static this_class* SafeDownCast(super_class* object) /* NOLINT(bugprone-macro-parentheses) */  \
    {                                                                                              \
        return object != nullptr && object->IsA(#this_class) ? static_cast<this_class*>(object)    \
                                                             : nullptr;                            \
    }

#define MACRO_CORE_TYPE(this_class, super_class) MACRO_CORE_TYPE_BASE(this_class, super_class)

#define MACRO_CORE_STANDARD_NEW(this_class)                                                        \
    this_class* this_class::New()                                                                  \
    {                                                                                              \
        return new this_class();                                                                   \
    }

namespace parallel_communicator
{
using bool_type      = int;
using windows_handle = void*;

namespace detail
{
template <typename T> void release(T* object)
{
    if (object != nullptr)
    {
        object->Delete();
    }
}
}  // namespace detail
}  // namespace parallel_communicator

#endif
