// SPDX-FileCopyrightText: Copyright (c) Ken Martin, Will Schroeder, Bill Lorensen
// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: BSD-3-Clause

/**
 * @class   parallel_multi_process_stream
 * @brief   stream used to pass data across processes
 * using parallel_multi_process_controller.
 *
 * parallel_multi_process_stream is used to pass data across processes. Using
 * parallel_multi_process_stream it is possible to send data whose length is not known
 * at the receiving end.
 *
 * @warning
 * Note, stream operators cannot be combined with the Push/Pop array operators.
 * For example, if you push an array to the stream,
 */

#ifndef parallel_multi_process_stream_h
#define parallel_multi_process_stream_h

#include <cstdint>
#include <string>  // needed for string.
#include <vector>  // needed for vector.

#include "parallel_macros.h"

namespace parallel_communicator
{

#define PARALLEL_COMMUNICATOR_LIBRARY_CORE
#include "parallel_communicator_export.h"
#undef PARALLEL_COMMUNICATOR_LIBRARY_CORE

class PARALLEL_COMMUNICATOR_API parallel_multi_process_stream
{
public:
    parallel_multi_process_stream();
    parallel_multi_process_stream(const parallel_multi_process_stream&);
    ~parallel_multi_process_stream();
    parallel_multi_process_stream& operator=(const parallel_multi_process_stream&);

    //@{
    /**
     * Add-to-stream operators. Adds to the end of the stream.
     */
    parallel_multi_process_stream& operator<<(double value);
    parallel_multi_process_stream& operator<<(float value);
    parallel_multi_process_stream& operator<<(int value);
    parallel_multi_process_stream& operator<<(char value);
    parallel_multi_process_stream& operator<<(bool value);
    parallel_multi_process_stream& operator<<(unsigned int value);
    parallel_multi_process_stream& operator<<(unsigned char value);
    parallel_multi_process_stream& operator<<(int64_t value);
    parallel_multi_process_stream& operator<<(uint64_t value);
    parallel_multi_process_stream& operator<<(const std::string& value);
    parallel_multi_process_stream& operator<<(const char* value);
    parallel_multi_process_stream& operator<<(const parallel_multi_process_stream&);
    //@}

    //@{
    /**
     * Remove-from-stream operators. Removes from the head of the stream.
     */
    parallel_multi_process_stream& operator>>(double& value);
    parallel_multi_process_stream& operator>>(float& value);
    parallel_multi_process_stream& operator>>(int& value);
    parallel_multi_process_stream& operator>>(char& value);
    parallel_multi_process_stream& operator>>(bool& value);
    parallel_multi_process_stream& operator>>(unsigned int& value);
    parallel_multi_process_stream& operator>>(unsigned char& value);
    parallel_multi_process_stream& operator>>(int64_t& value);
    parallel_multi_process_stream& operator>>(uint64_t& value);
    parallel_multi_process_stream& operator>>(std::string& value);
    parallel_multi_process_stream& operator>>(parallel_multi_process_stream&);
    //@}

    //@{
    /**
     * Add-array-to-stream methods. Adds to the end of the stream
     */
    void Push(double array[], unsigned int size);
    void Push(float array[], unsigned int size);
    void Push(int array[], unsigned int size);
    void Push(char array[], unsigned int size);
    void Push(unsigned int array[], unsigned int size);
    void Push(unsigned char array[], unsigned int size);
    void Push(int64_t array[], unsigned int size);
    void Push(uint64_t array[], unsigned int size);
    //@}

    //@{
    /**
     * Remove-array-to-stream methods. Removes from the head of the stream.
     * Note: If the input array is nullptr, the array will be allocated internally
     * and the calling application is responsible for properly de-allocating it.
     * If the input array is not nullptr, it is expected to match the size of the
     * data internally, and this method would just fill in the data.
     */
    void Pop(double*& array, unsigned int& size);
    void Pop(float*& array, unsigned int& size);
    void Pop(int*& array, unsigned int& size);
    void Pop(char*& array, unsigned int& size);
    void Pop(unsigned int*& array, unsigned int& size);
    void Pop(unsigned char*& array, unsigned int& size);
    void Pop(int64_t*& array, unsigned int& size);
    void Pop(uint64_t*& array, unsigned int& size);
    //@}

    /**
     * Clears everything in the stream.
     */
    void Reset();

    /**
     * Returns the size of the stream.
     */
    int Size();

    /**
     * Returns the size of the raw data returned by GetRawData. This
     * includes 1 byte to store the endian type.
     */
    int RawSize() { return (this->Size() + 1); };

    /**
     * Returns true iff the stream is empty.
     */
    bool Empty();

    //@{
    /**
     * Serialization methods used to save/restore the stream to/from raw data.
     * Note: The 1st byte of the raw data buffer consists of the endian type.
     */
    void                       GetRawData(std::vector<unsigned char>& data) const;
    void                       GetRawData(unsigned char*& data, unsigned int& size);
    void                       SetRawData(const std::vector<unsigned char>& data);
    void                       SetRawData(const unsigned char*, unsigned int size);
    std::vector<unsigned char> GetRawData() const;
    //@}

private:
    class internals;
    internals*    Internals;
    unsigned char Endianness;
    enum : std::uint8_t
    {
        BigEndian,
        LittleEndian
    };
};
}  // namespace parallel_communicator
#endif
