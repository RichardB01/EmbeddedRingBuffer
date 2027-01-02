/* Changelog ------------------------------------------------------------------
 *  06/06/2021     Initial version
 * ---------------------------------------------------------------------------*/

#ifndef RINGBUFFER_H
#define RINGBUFFER_H

#include "Block.h"

#include <string.h>

/**
 * @brief            A ring buffer is a FIFO structure that can be used to
 *                     spool data between devices.
 *
 *                     There is a Skip() function that allows the client to
 *                     control when the read cursor is changed. This is so the
 *                     client can perform an action after Read() without the
 *                     write cursor overwriting data while the read block is used.
 *
 *                     For e.g with the sequence of events:
 *                         1.    Read(1000, false)
 *                         2.    Busy writing to sd card for 5 seconds
 *                         3.    Skip()
 *
 *                     Because the skip isn't called until the writing
 *                     has finished, another thread can .Append() without
 *                     corrupting the data being written.
 *
 *
 * @attention        The ring buffer can only contain Length-1 number of entries,
 *                   because the last index is reserved for overrun checks.
 *
 * @tparam Length    The length of the backing store array.
 * @tparam T         The type of data stored.
 */
template<unsigned int LENGTH, class T>
class RingBuffer
{
public:
    RingBuffer() : read_position(0), write_position(0)
    {
    }

    ~RingBuffer()
    {
    }

    /**
     * @brief     Appends a value the end of the
     *            buffer.
     */
    void Append(T value)
    {
        /*
         * Snapshot write_position once and compute the wrapped next index
         * without division. If it matches read_position the buffer is full.
         */
        const unsigned int wp = write_position;
        const unsigned int next_write =
                Wrap<(LENGTH & (LENGTH - 1U)) == 0U>::Next(wp);

        if (next_write == read_position)
        {
            /*
             * Tried to append a value while the buffer is full.
             */
            overrun_flag = true;
        }
        else
        {
            /*
             * Buffer isn't full yet, write to the curr write position
             * and increment it by 1.
             */
            overrun_flag   = false;
            data[wp]       = value;
            write_position = next_write;
        }
    }

    /**
     * @brief                        Retrieve a continuous block of
     *                               valid buffered data.
     * @param num_reads_requested    How many reads are required.
     * @return                       A block of items containing the maximum
     *                               number the buffer can provide at this time.
     */
    Block<T> Read(unsigned int num_reads_requested)
    {
        /*
         * Snapshot both cursors once so the contiguous span (which cannot
         * bridge the 0 index) is computed consistently without redundant
         * volatile loads.
         */
        const unsigned int rp         = read_position;
        const unsigned int wp         = write_position;
        const unsigned int contiguous = (rp > wp) ? (LENGTH - rp) : (wp - rp);
        const unsigned int count      = (num_reads_requested < contiguous)
                                                ? num_reads_requested
                                                : contiguous;

        Block<T> block;
        block.SetStart(&(data[rp]));
        block.SetLength(count);
        return block;
    }

    /**
     * @brief    Advances the read position.
     *
     */
    void Skip(unsigned int num_reads)
    {
        const unsigned int rp = read_position;
        read_position =
                Wrap<(LENGTH & (LENGTH - 1U)) == 0U>::Advance(rp, num_reads);
    }

    bool Overrun()
    { return overrun_flag; }

    /**
     * @brief    The total size of the ring buffer including the full position.
     *
     */
    unsigned int Length()
    { return LENGTH; }

    /**
     * @brief    Returns the number of reads available.
     *
     */
    unsigned int Available()
    {
        const unsigned int rp = read_position;
        const unsigned int wp = write_position;
        return (rp > wp) ? ((LENGTH - rp) + wp) : (wp - rp);
    }

private:
    /*
     * Compile-time index wrap helpers for 0 <= pos < LENGTH.
     * Power-of-two lengths use bitmasking; non-power-of-two lengths avoid
     * division on the common path while falling back to modulo for
     * delta >= LENGTH.
     */
    template<bool IsPowerOfTwo, int Dummy = 0>
    struct Wrap;

    template<int Dummy>
    struct Wrap<true, Dummy>
    {
        static unsigned int Next(unsigned int pos)
        { return (pos + 1U) & (LENGTH - 1U); }

        static unsigned int Advance(unsigned int pos, unsigned int delta)
        { return (pos + delta) & (LENGTH - 1U); }
    };

    template<int Dummy>
    struct Wrap<false, Dummy>
    {
        static unsigned int Next(unsigned int pos)
        {
            const unsigned int next = pos + 1U;
            return (next == LENGTH) ? 0U : next;
        }

        static unsigned int Advance(unsigned int pos, unsigned int delta)
        {
            if (delta < LENGTH)
            {
                const unsigned int rem = LENGTH - pos;
                return (delta >= rem) ? (delta - rem) : (pos + delta);
            }
            return (pos + delta) % LENGTH;
        }
    };

    volatile unsigned int read_position;
    volatile unsigned int write_position;
    bool overrun_flag;

    T data[LENGTH];
};

#endif
