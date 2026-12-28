// SPDX-FileCopyrightText: Copyright (c) Ken Martin, Will Schroeder, Bill Lorensen
// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: BSD-3-Clause

#include "parallel_multi_process_stream.h"

#include <cassert>
#include <deque>
#include <iterator>

#include "byte_swap.h"  // Needed for byte swapping

namespace parallel_communicator
{
#ifdef HOST_BIG_ENDIAN
#define swap4 byte_swap::Swap4LE
#define swap4_range byte_swap::Swap4LERange
#define swap8 byte_swap::Swap8LE
#define swap8_range byte_swap::Swap8LERange
#else
#define swap4 byte_swap::Swap4BE
#define swap4_range byte_swap::Swap4BERange
#define swap8 byte_swap::Swap8BE
#define swap8_range byte_swap::Swap8BERange
#endif

class parallel_multi_process_stream::internals
{
public:
    typedef std::deque<unsigned char> DataType;
    DataType                          Data;

    enum Types : std::uint8_t
    {
        int32_value,
        uint32_value,
        char_value,
        uchar_value,
        double_value,
        float_value,
        string_value,
        int64_value,
        uint64_value,
        stream_value
    };

    void Push(const unsigned char* data, size_t length)
    {
        for (size_t cc = 0; cc < length; cc++)
        {
            this->Data.push_back(data[cc]);
        }
    }

    void Pop(unsigned char* data, size_t length)
    {
        for (size_t cc = 0; cc < length; cc++)
        {
            data[cc] = this->Data.front();
            this->Data.pop_front();
        }
    }

    void SwapBytes()
    {
        DataType::iterator iter = this->Data.begin();
        while (iter != this->Data.end())
        {
            unsigned char type     = *iter;
            int           wordSize = 1;
            ++iter;
            switch (type)
            {
            case int32_value:
            case uint32_value:
                wordSize = sizeof(int);
                break;

            case float_value:
                wordSize = sizeof(float);
                break;

            case double_value:
                wordSize = sizeof(double);
                break;

            case char_value:
            case uchar_value:
                wordSize = sizeof(char);
                break;

            case stream_value:
            case string_value:
                // The next word is an int length (string size, or stream byte count).
                wordSize = sizeof(int);
                break;

            case int64_value:
            case uint64_value:
            default:
                // int64 and uint64 payloads are a 4-byte count plus raw elements.
                // Swapping them as one word would cross that boundary.
                wordSize = 1;
                break;
            }

            switch (wordSize)
            {
            case 1:
                break;
            case 4:
                swap4(&(*iter));
                break;
            case 8:
                swap8(&(*iter));
                break;
            default:
                break;
            }

            // In case of string we don't need to swap char values
            int nbSkip = 0;
            if (type == string_value || type == stream_value)
            {
                nbSkip = *reinterpret_cast<int*>(&*iter);
            }

            while (wordSize > 0)
            {
                ++iter;
                wordSize--;
            }

            std::advance(iter, nbSkip);
        }
    }
};

//----------------------------------------------------------------------------
parallel_multi_process_stream::parallel_multi_process_stream()
{
    this->Internals = new parallel_multi_process_stream::internals();
#ifdef HOST_BIG_ENDIAN
    this->Endianness = parallel_multi_process_stream::BigEndian;
#else
    this->Endianness = parallel_multi_process_stream::LittleEndian;
#endif
}

//----------------------------------------------------------------------------
parallel_multi_process_stream::~parallel_multi_process_stream()
{
    delete this->Internals;
    this->Internals = nullptr;
}

//----------------------------------------------------------------------------
parallel_multi_process_stream::parallel_multi_process_stream(
    const parallel_multi_process_stream& other)
{
    this->Internals       = new parallel_multi_process_stream::internals();
    this->Internals->Data = other.Internals->Data;
    this->Endianness      = other.Endianness;
}

//----------------------------------------------------------------------------
parallel_multi_process_stream& parallel_multi_process_stream::operator=(
    const parallel_multi_process_stream& other)
{
    if (this != &other)
    {
        this->Internals->Data = other.Internals->Data;
        this->Endianness      = other.Endianness;
    }
    return (*this);
}

//----------------------------------------------------------------------------
void parallel_multi_process_stream::Reset()
{
    this->Internals->Data.clear();
}

//----------------------------------------------------------------------------
int parallel_multi_process_stream::Size()
{
    return (static_cast<int>(this->Internals->Data.size()));
}

//----------------------------------------------------------------------------
bool parallel_multi_process_stream::Empty()
{
    return (this->Internals->Data.empty());
}

//----------------------------------------------------------------------------
void parallel_multi_process_stream::Push(double array[], unsigned int size)
{
    assert("pre: array is nullptr!" && (array != nullptr));
    this->Internals->Data.push_back(internals::double_value);
    this->Internals->Push(reinterpret_cast<unsigned char*>(&size), sizeof(unsigned int));
    this->Internals->Push(reinterpret_cast<unsigned char*>(array), sizeof(double) * size);
}

//----------------------------------------------------------------------------
void parallel_multi_process_stream::Push(float array[], unsigned int size)
{
    assert("pre: array is nullptr!" && (array != nullptr));
    this->Internals->Data.push_back(internals::float_value);
    this->Internals->Push(reinterpret_cast<unsigned char*>(&size), sizeof(unsigned int));
    this->Internals->Push(reinterpret_cast<unsigned char*>(array), sizeof(float) * size);
}

//----------------------------------------------------------------------------
void parallel_multi_process_stream::Push(int array[], unsigned int size)
{
    assert("pre: array is nullptr!" && (array != nullptr));
    this->Internals->Data.push_back(internals::int32_value);
    this->Internals->Push(reinterpret_cast<unsigned char*>(&size), sizeof(unsigned int));
    this->Internals->Push(reinterpret_cast<unsigned char*>(array), sizeof(int) * size);
}

//----------------------------------------------------------------------------
void parallel_multi_process_stream::Push(char array[], unsigned int size)
{
    assert("pre: array is nullptr!" && (array != nullptr));
    this->Internals->Data.push_back(internals::char_value);
    this->Internals->Push(reinterpret_cast<unsigned char*>(&size), sizeof(unsigned int));
    this->Internals->Push(reinterpret_cast<unsigned char*>(array), sizeof(char) * size);
}

//----------------------------------------------------------------------------
void parallel_multi_process_stream::Push(unsigned int array[], unsigned int size)
{
    assert("pre: array is nullptr!" && (array != nullptr));
    this->Internals->Data.push_back(internals::uint32_value);
    this->Internals->Push(reinterpret_cast<unsigned char*>(&size), sizeof(unsigned int));
    this->Internals->Push(reinterpret_cast<unsigned char*>(array), sizeof(unsigned int) * size);
}

//----------------------------------------------------------------------------
void parallel_multi_process_stream::Push(unsigned char array[], unsigned int size)
{
    assert("pre: array is nullptr!" && (array != nullptr));
    this->Internals->Data.push_back(internals::uchar_value);
    this->Internals->Push(reinterpret_cast<unsigned char*>(&size), sizeof(unsigned int));
    this->Internals->Push(array, size);
}

//----------------------------------------------------------------------------
void parallel_multi_process_stream::Push(int64_t array[], unsigned int size)
{
    assert("pre: array is nullptr!" && (array != nullptr));
    this->Internals->Data.push_back(internals::int64_value);
    this->Internals->Push(reinterpret_cast<unsigned char*>(&size), sizeof(unsigned int));
    this->Internals->Push(reinterpret_cast<unsigned char*>(array), sizeof(uint64_t) * size);
}

//----------------------------------------------------------------------------
void parallel_multi_process_stream::Push(uint64_t array[], unsigned int size)
{
    assert("pre: array is nullptr!" && (array != nullptr));
    this->Internals->Data.push_back(internals::uint64_value);
    this->Internals->Push(reinterpret_cast<unsigned char*>(&size), sizeof(unsigned int));
    this->Internals->Push(reinterpret_cast<unsigned char*>(array), sizeof(uint64_t) * size);
}

//----------------------------------------------------------------------------
void parallel_multi_process_stream::Pop(double*& array, unsigned int& size)
{
    assert("pre: stream data must be double" &&
           this->Internals->Data.front() == internals::double_value);
    this->Internals->Data.pop_front();

    if (array == nullptr)
    {
        // Get the size of the array
        this->Internals->Pop(reinterpret_cast<unsigned char*>(&size), sizeof(unsigned int));

        // Allocate array
        array = new double[size];
        assert("ERROR: cannot allocate array" && (array != nullptr));
    }
    else
    {
        unsigned int sz;

        // Get the size of the array
        this->Internals->Pop(reinterpret_cast<unsigned char*>(&sz), sizeof(unsigned int));
        assert("ERROR: input array size does not match size of data" && (sz == size));
    }

    // Pop the array data
    this->Internals->Pop(reinterpret_cast<unsigned char*>(array), sizeof(double) * size);
}

//----------------------------------------------------------------------------
void parallel_multi_process_stream::Pop(float*& array, unsigned int& size)
{
    assert("pre: stream data must be float" &&
           this->Internals->Data.front() == internals::float_value);
    this->Internals->Data.pop_front();

    if (array == nullptr)
    {
        // Get the size of the array
        this->Internals->Pop(reinterpret_cast<unsigned char*>(&size), sizeof(unsigned int));

        // Allocate array
        array = new float[size];
        assert("ERROR: cannot allocate array" && (array != nullptr));
    }
    else
    {
        unsigned int sz;

        // Get the size of the array
        this->Internals->Pop(reinterpret_cast<unsigned char*>(&sz), sizeof(unsigned int));
        assert("ERROR: input array size does not match size of data" && (sz == size));
    }

    // Pop the array data
    this->Internals->Pop(reinterpret_cast<unsigned char*>(array), sizeof(float) * size);
}

//----------------------------------------------------------------------------
void parallel_multi_process_stream::Pop(int*& array, unsigned int& size)
{
    assert(
        "pre: stream data must be int" && this->Internals->Data.front() == internals::int32_value);
    this->Internals->Data.pop_front();

    if (array == nullptr)
    {
        // Get the size of the array
        this->Internals->Pop(reinterpret_cast<unsigned char*>(&size), sizeof(unsigned int));

        // Allocate the array
        array = new int[size];
        assert("ERROR: cannot allocate array" && (array != nullptr));
    }
    else
    {
        unsigned int sz;

        // Get the size of the array
        this->Internals->Pop(reinterpret_cast<unsigned char*>(&sz), sizeof(unsigned int));
        assert("ERROR: input array size does not match size of data" && (sz == size));
    }

    // Pop the array data
    this->Internals->Pop(reinterpret_cast<unsigned char*>(array), sizeof(int) * size);
}

//----------------------------------------------------------------------------
void parallel_multi_process_stream::Pop(char*& array, unsigned int& size)
{
    assert("pre: stream data must be of type char" &&
           this->Internals->Data.front() == internals::char_value);
    this->Internals->Data.pop_front();

    if (array == nullptr)
    {
        // Get the size of the array
        this->Internals->Pop(reinterpret_cast<unsigned char*>(&size), sizeof(unsigned int));

        // Allocate the array
        array = new char[size];
        assert("ERROR: cannot allocate array" && (array != nullptr));
    }
    else
    {
        unsigned int sz;

        // Get the size of the array
        this->Internals->Pop(reinterpret_cast<unsigned char*>(&sz), sizeof(unsigned int));
        assert("ERROR: input array size does not match size of data" && (sz == size));
    }

    // Pop the array data
    this->Internals->Pop(reinterpret_cast<unsigned char*>(array), sizeof(char) * size);
}

//----------------------------------------------------------------------------
void parallel_multi_process_stream::Pop(unsigned int*& array, unsigned int& size)
{
    assert("pre: stream data must be of type unsigned int" &&
           this->Internals->Data.front() == internals::uint32_value);
    this->Internals->Data.pop_front();

    if (array == nullptr)
    {
        // Get the size of the array
        this->Internals->Pop(reinterpret_cast<unsigned char*>(&size), sizeof(unsigned int));

        // Allocate the array
        array = new unsigned int[size];
        assert("ERROR: cannot allocate array" && (array != nullptr));
    }
    else
    {
        unsigned int sz;

        // Get the size of the array
        this->Internals->Pop(reinterpret_cast<unsigned char*>(&sz), sizeof(unsigned int));
        assert("ERROR: input array size does not match size of data" && (sz == size));
    }

    // Pop the array data
    this->Internals->Pop(reinterpret_cast<unsigned char*>(array), sizeof(unsigned int) * size);
}

//----------------------------------------------------------------------------
void parallel_multi_process_stream::Pop(unsigned char*& array, unsigned int& size)
{
    assert("pre: stream data must be of type unsigned char" &&
           this->Internals->Data.front() == internals::uchar_value);
    this->Internals->Data.pop_front();

    if (array == nullptr)
    {
        // Get the size of the array
        this->Internals->Pop(reinterpret_cast<unsigned char*>(&size), sizeof(unsigned int));

        // Allocate the array
        array = new unsigned char[size];
        assert("ERROR: cannot allocate array" && (array != nullptr));
    }
    else
    {
        unsigned int sz;

        // Get the size of the array
        this->Internals->Pop(reinterpret_cast<unsigned char*>(&sz), sizeof(unsigned int));
        assert("ERROR: input array size does not match size of data" && (sz == size));
    }

    // Pop the array data
    this->Internals->Pop(array, size);
}

//----------------------------------------------------------------------------
void parallel_multi_process_stream::Pop(int64_t*& array, unsigned int& size)
{
    assert("pre: stream data must be of type int64_t" &&
           this->Internals->Data.front() == internals::int64_value);
    this->Internals->Data.pop_front();

    if (array == nullptr)
    {
        // Get the size of the array
        this->Internals->Pop(reinterpret_cast<unsigned char*>(&size), sizeof(unsigned int));

        // Allocate the array
        array = new int64_t[size];
        assert("ERROR: cannot allocate array" && (array != nullptr));
    }
    else
    {
        unsigned int sz;

        // Get the size of the array
        this->Internals->Pop(reinterpret_cast<unsigned char*>(&sz), sizeof(unsigned int));
        assert("ERROR: input array size does not match size of data" && (sz == size));
    }

    // Pop the array data
    this->Internals->Pop(reinterpret_cast<unsigned char*>(array), sizeof(int64_t) * size);
}

//----------------------------------------------------------------------------
void parallel_multi_process_stream::Pop(uint64_t*& array, unsigned int& size)
{
    assert("pre: stream data must be of type uint64_t" &&
           this->Internals->Data.front() == internals::uint64_value);
    this->Internals->Data.pop_front();

    if (array == nullptr)
    {
        // Get the size of the array
        this->Internals->Pop(reinterpret_cast<unsigned char*>(&size), sizeof(unsigned int));

        // Allocate the array
        array = new uint64_t[size];
        assert("ERROR: cannot allocate array" && (array != nullptr));
    }
    else
    {
        unsigned int sz;

        // Get the size of the array
        this->Internals->Pop(reinterpret_cast<unsigned char*>(&sz), sizeof(unsigned int));
        assert("ERROR: input array size does not match size of data" && (sz == size));
    }

    // Pop the array data
    this->Internals->Pop(reinterpret_cast<unsigned char*>(array), sizeof(uint64_t) * size);
}

//----------------------------------------------------------------------------
parallel_multi_process_stream& parallel_multi_process_stream::operator<<(double value)
{
    this->Internals->Data.push_back(internals::double_value);
    this->Internals->Push(reinterpret_cast<unsigned char*>(&value), sizeof(double));
    return (*this);
}

//----------------------------------------------------------------------------
parallel_multi_process_stream& parallel_multi_process_stream::operator<<(float value)
{
    this->Internals->Data.push_back(internals::float_value);
    this->Internals->Push(reinterpret_cast<unsigned char*>(&value), sizeof(float));
    return (*this);
}

//----------------------------------------------------------------------------
parallel_multi_process_stream& parallel_multi_process_stream::operator<<(int value)
{
    this->Internals->Data.push_back(internals::int32_value);
    this->Internals->Push(reinterpret_cast<unsigned char*>(&value), sizeof(int));
    return (*this);
}

//----------------------------------------------------------------------------
parallel_multi_process_stream& parallel_multi_process_stream::operator<<(char value)
{
    this->Internals->Data.push_back(internals::char_value);
    this->Internals->Push(reinterpret_cast<unsigned char*>(&value), sizeof(char));
    return (*this);
}

//----------------------------------------------------------------------------
parallel_multi_process_stream& parallel_multi_process_stream::operator<<(bool v)
{
    char value = v;
    this->Internals->Data.push_back(internals::char_value);
    this->Internals->Push(reinterpret_cast<unsigned char*>(&value), sizeof(char));
    return (*this);
}

//----------------------------------------------------------------------------
parallel_multi_process_stream& parallel_multi_process_stream::operator<<(unsigned int value)
{
    this->Internals->Data.push_back(internals::uint32_value);
    this->Internals->Push(reinterpret_cast<unsigned char*>(&value), sizeof(unsigned int));
    return (*this);
}

//----------------------------------------------------------------------------
parallel_multi_process_stream& parallel_multi_process_stream::operator<<(unsigned char value)
{
    this->Internals->Data.push_back(internals::uchar_value);
    this->Internals->Push(&value, sizeof(unsigned char));
    return (*this);
}

//-----------------------------------------------------------------------------
parallel_multi_process_stream& parallel_multi_process_stream::operator<<(int64_t value)
{
    this->Internals->Data.push_back(internals::int64_value);
    this->Internals->Push(reinterpret_cast<unsigned char*>(&value), sizeof(int64_t));
    return (*this);
}

//-----------------------------------------------------------------------------
parallel_multi_process_stream& parallel_multi_process_stream::operator<<(uint64_t value)
{
    this->Internals->Data.push_back(internals::uint64_value);
    this->Internals->Push(reinterpret_cast<unsigned char*>(&value), sizeof(uint64_t));
    return (*this);
}

//----------------------------------------------------------------------------
parallel_multi_process_stream& parallel_multi_process_stream::operator<<(const char* value)
{
    this->operator<<(std::string(value));
    return *this;
}

//----------------------------------------------------------------------------
parallel_multi_process_stream& parallel_multi_process_stream::operator<<(const std::string& value)
{
    // Find the real string size
    int size = static_cast<int>(value.size());

    // Set the type
    this->Internals->Data.push_back(internals::string_value);

    // Set the string size
    this->Internals->Push(reinterpret_cast<unsigned char*>(&size), sizeof(int));

    // Set the string content
    for (int idx = 0; idx < size; idx++)
    {
        this->Internals->Push(reinterpret_cast<const unsigned char*>(&value[idx]), sizeof(char));
    }
    return (*this);
}

//----------------------------------------------------------------------------
parallel_multi_process_stream& parallel_multi_process_stream::operator<<(
    const parallel_multi_process_stream& value)
{
    unsigned int size = static_cast<unsigned int>(value.Internals->Data.size());
    size += 1;
    this->Internals->Data.push_back(internals::stream_value);
    this->Internals->Push(reinterpret_cast<unsigned char*>(&size), sizeof(unsigned int));
    this->Internals->Data.push_back(value.Endianness);
    this->Internals->Data.insert(
        this->Internals->Data.end(), value.Internals->Data.begin(), value.Internals->Data.end());
    return (*this);
}

//----------------------------------------------------------------------------
parallel_multi_process_stream& parallel_multi_process_stream::operator>>(
    parallel_multi_process_stream& value)
{
    assert(this->Internals->Data.front() == internals::stream_value);
    this->Internals->Data.pop_front();

    unsigned int size;
    this->Internals->Pop(reinterpret_cast<unsigned char*>(&size), sizeof(unsigned int));

    assert(size >= 1);
    this->Internals->Pop(&value.Endianness, 1);
    size--;

    value.Internals->Data.resize(size);
    this->Internals->Pop(&value.Internals->Data[0], size);
    return (*this);
}

//----------------------------------------------------------------------------
parallel_multi_process_stream& parallel_multi_process_stream::operator>>(double& value)
{
    assert(this->Internals->Data.front() == internals::double_value);
    this->Internals->Data.pop_front();
    this->Internals->Pop(reinterpret_cast<unsigned char*>(&value), sizeof(double));
    return (*this);
}

//----------------------------------------------------------------------------
parallel_multi_process_stream& parallel_multi_process_stream::operator>>(float& value)
{
    assert(this->Internals->Data.front() == internals::float_value);
    this->Internals->Data.pop_front();
    this->Internals->Pop(reinterpret_cast<unsigned char*>(&value), sizeof(float));
    return (*this);
}

//----------------------------------------------------------------------------
parallel_multi_process_stream& parallel_multi_process_stream::operator>>(int& value)
{
    // Automatically convert 64 bit values in case we are trying to transfer
    // int64_t with processes compiled with 32/64 values.
    if (this->Internals->Data.front() == internals::int64_value)
    {
        int64_t value64;
        (*this) >> value64;
        value = static_cast<int>(value64);
        return (*this);
    }
    assert(this->Internals->Data.front() == internals::int32_value);
    this->Internals->Data.pop_front();
    this->Internals->Pop(reinterpret_cast<unsigned char*>(&value), sizeof(int));
    return (*this);
}

//----------------------------------------------------------------------------
parallel_multi_process_stream& parallel_multi_process_stream::operator>>(char& value)
{
    assert(this->Internals->Data.front() == internals::char_value);
    this->Internals->Data.pop_front();
    this->Internals->Pop(reinterpret_cast<unsigned char*>(&value), sizeof(char));
    return (*this);
}

//----------------------------------------------------------------------------
parallel_multi_process_stream& parallel_multi_process_stream::operator>>(bool& v)
{
    char value;
    assert(this->Internals->Data.front() == internals::char_value);
    this->Internals->Data.pop_front();
    this->Internals->Pop(reinterpret_cast<unsigned char*>(&value), sizeof(char));
    v = (value != 0);
    return (*this);
}

//----------------------------------------------------------------------------
parallel_multi_process_stream& parallel_multi_process_stream::operator>>(unsigned int& value)
{
    assert(this->Internals->Data.front() == internals::uint32_value);
    this->Internals->Data.pop_front();
    this->Internals->Pop(reinterpret_cast<unsigned char*>(&value), sizeof(unsigned int));
    return (*this);
}

//----------------------------------------------------------------------------
parallel_multi_process_stream& parallel_multi_process_stream::operator>>(unsigned char& value)
{
    assert(this->Internals->Data.front() == internals::uchar_value);
    this->Internals->Data.pop_front();
    this->Internals->Pop(reinterpret_cast<unsigned char*>(&value), sizeof(unsigned char));
    return (*this);
}

//----------------------------------------------------------------------------
parallel_multi_process_stream& parallel_multi_process_stream::operator>>(int64_t& value)
{
    // Automatically convert 64 bit values in case we are trying to transfer
    // int64_t with processes compiled with 32/64 values.
    if (this->Internals->Data.front() == internals::int32_value)
    {
        int value32;
        (*this) >> value32;
        value = value32;
        return (*this);
    }
    assert(this->Internals->Data.front() == internals::int64_value);
    this->Internals->Data.pop_front();
    this->Internals->Pop(reinterpret_cast<unsigned char*>(&value), sizeof(int64_t));
    return (*this);
}

//----------------------------------------------------------------------------
parallel_multi_process_stream& parallel_multi_process_stream::operator>>(uint64_t& value)
{
    assert(this->Internals->Data.front() == internals::uint64_value);
    this->Internals->Data.pop_front();
    this->Internals->Pop(reinterpret_cast<unsigned char*>(&value), sizeof(uint64_t));
    return (*this);
}

//----------------------------------------------------------------------------
parallel_multi_process_stream& parallel_multi_process_stream::operator>>(std::string& value)
{
    value = "";
    assert(this->Internals->Data.front() == internals::string_value);
    this->Internals->Data.pop_front();
    int stringSize;
    this->Internals->Pop(reinterpret_cast<unsigned char*>(&stringSize), sizeof(int));
    char c_value;
    for (int idx = 0; idx < stringSize; idx++)
    {
        this->Internals->Pop(reinterpret_cast<unsigned char*>(&c_value), sizeof(char));
        value += c_value;
    }
    return (*this);
}

//----------------------------------------------------------------------------
std::vector<unsigned char> parallel_multi_process_stream::GetRawData() const
{
    std::vector<unsigned char> data;
    this->GetRawData(data);
    return data;
}

//----------------------------------------------------------------------------
void parallel_multi_process_stream::GetRawData(std::vector<unsigned char>& data) const
{
    data.clear();
    data.push_back(this->Endianness);
    data.resize(1 + this->Internals->Data.size());
    internals::DataType::iterator iter;
    int                           cc = 1;
    for (iter = this->Internals->Data.begin(); iter != this->Internals->Data.end(); ++iter, ++cc)
    {
        data[cc] = (*iter);
    }
}

//----------------------------------------------------------------------------
void parallel_multi_process_stream::SetRawData(const std::vector<unsigned char>& data)
{
    this->Internals->Data.clear();
    unsigned char                              endianness = data.front();
    std::vector<unsigned char>::const_iterator iter       = data.begin();
    ++iter;
    this->Internals->Data.resize(data.size() - 1);
    int cc = 0;
    for (; iter != data.end(); ++iter, ++cc)
    {
        this->Internals->Data[cc] = *iter;
    }
    if (this->Endianness != endianness)
    {
        this->Internals->SwapBytes();
    }
}

//----------------------------------------------------------------------------
void parallel_multi_process_stream::GetRawData(unsigned char*& data, unsigned int& size)
{
    delete[] data;

    size = this->Size() + 1;
    data = new unsigned char[size + 1];
    assert("pre: cannot allocate raw data buffer" && (data != nullptr));

    data[0]                            = this->Endianness;
    internals::DataType::iterator iter = this->Internals->Data.begin();
    for (int idx = 1; iter != this->Internals->Data.end(); ++iter, ++idx)
    {
        data[idx] = *iter;
    }
}

//----------------------------------------------------------------------------
void parallel_multi_process_stream::SetRawData(const unsigned char* data, unsigned int size)
{
    this->Internals->Data.clear();
    if (size > 0)
    {
        unsigned char endianness = data[0];
        this->Internals->Data.resize(size - 1);
        int cc = 0;
        for (; cc < static_cast<int>(size - 1); cc++)
        {
            this->Internals->Data[cc] = data[cc + 1];
        }
        if (this->Endianness != endianness)
        {
            this->Internals->SwapBytes();
        }
    }
}
}  // namespace parallel_communicator