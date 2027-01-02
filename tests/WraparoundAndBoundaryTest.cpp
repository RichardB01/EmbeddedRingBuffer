/**
 * This test verifies RingBuffer cursor wraparound, contiguous Read clamping,
 * Available accounting, Overrun transitions, and Skip edge cases across both
 * power-of-two and non-power-of-two capacities.
 */

#include <RingBuffer.h>

#include <stddef.h>

template<unsigned int LENGTH>
static int VerifyModel(void)
{
    RingBuffer<LENGTH, unsigned int> rb;
    unsigned int ref_data[LENGTH];
    unsigned int ref_rp = 0U;
    unsigned int ref_wp = 0U;
    bool ref_overrun    = false;

    if (rb.Length() != LENGTH || rb.Available() != 0U)
    {
        return 1;
    }

    /* 1. Fill to capacity (LENGTH - 1) and trigger two overruns. */
    for (unsigned int i = 0U; i < LENGTH + 2U; ++i)
    {
        const unsigned int val = i * 17U + 5U;
        rb.Append(val);

        const unsigned int nxt = (ref_wp + 1U) % LENGTH;
        if (nxt == ref_rp)
        {
            ref_overrun = true;
        }
        else
        {
            ref_overrun      = false;
            ref_data[ref_wp] = val;
            ref_wp           = nxt;
        }

        const unsigned int ref_avail = (ref_rp > ref_wp)
                                               ? ((LENGTH - ref_rp) + ref_wp)
                                               : (ref_wp - ref_rp);
        if (rb.Overrun() != ref_overrun || rb.Available() != ref_avail)
        {
            return 2;
        }
    }

    /* 2. Drain with boundary request sizes (0, 1, half, exact, >LENGTH). */
    const unsigned int reqs[6] = {0U,          1U,     (LENGTH / 2U) + 1U,
                                  LENGTH - 1U, LENGTH, LENGTH + 7U};
    for (unsigned int r = 0U; r < 6U; ++r)
    {
        const unsigned int req  = reqs[r];
        Block<unsigned int> blk = rb.Read(req);
        const unsigned int ref_contig =
                (ref_rp > ref_wp) ? (LENGTH - ref_rp) : (ref_wp - ref_rp);
        const unsigned int ref_len = (req < ref_contig) ? req : ref_contig;

        if (blk.Length() != ref_len)
        {
            return 3;
        }
        for (unsigned int j = 0U; j < ref_len; ++j)
        {
            if (blk.At(j) != ref_data[ref_rp + j])
            {
                return 4;
            }
        }
        rb.Skip(blk.Length());
        ref_rp = (ref_rp + ref_len) % LENGTH;

        const unsigned int ref_avail = (ref_rp > ref_wp)
                                               ? ((LENGTH - ref_rp) + ref_wp)
                                               : (ref_wp - ref_rp);
        if (rb.Available() != ref_avail)
        {
            return 5;
        }
    }

    /* 3. Repeated wraparound cycles exercising rp > wp, exact boundary
     *    (delta == LENGTH - rp), and partial wraps (delta > LENGTH - rp). */
    unsigned int seq = 100U;
    for (unsigned int cyc = 0U; cyc < 16U; ++cyc)
    {
        const unsigned int batch =
                (LENGTH > 1U) ? ((cyc * 5U + 3U) % LENGTH) : 1U;
        for (unsigned int i = 0U; i < batch; ++i)
        {
            const unsigned int val = seq++;
            rb.Append(val);

            const unsigned int nxt = (ref_wp + 1U) % LENGTH;
            if (nxt == ref_rp)
            {
                ref_overrun = true;
            }
            else
            {
                ref_overrun      = false;
                ref_data[ref_wp] = val;
                ref_wp           = nxt;
            }

            if (rb.Overrun() != ref_overrun)
            {
                return 6;
            }
        }

        const unsigned int req  = (cyc % 4U == 0U) ? LENGTH : ((cyc * 3U) + 1U);
        Block<unsigned int> blk = rb.Read(req);
        const unsigned int ref_contig =
                (ref_rp > ref_wp) ? (LENGTH - ref_rp) : (ref_wp - ref_rp);
        const unsigned int ref_len = (req < ref_contig) ? req : ref_contig;

        if (blk.Length() != ref_len)
        {
            return 7;
        }
        for (unsigned int j = 0U; j < ref_len; ++j)
        {
            if (blk.At(j) != ref_data[ref_rp + j])
            {
                return 8;
            }
        }
        rb.Skip(ref_len);
        ref_rp = (ref_rp + ref_len) % LENGTH;

        const unsigned int ref_avail = (ref_rp > ref_wp)
                                               ? ((LENGTH - ref_rp) + ref_wp)
                                               : (ref_wp - ref_rp);
        if (rb.Available() != ref_avail)
        {
            return 9;
        }
    }

    /* 4. Explicit Skip boundary deltas: 0, 1, exact wrap (LENGTH - rp),
     *    LENGTH - 1, LENGTH, and > LENGTH (modulo fallback). */
    const unsigned int exact_wrap = LENGTH - ref_rp;
    const unsigned int deltas[7]  = {0U,
                                     1U,
                                     exact_wrap,
                                     (LENGTH > 0U) ? (LENGTH - 1U) : 0U,
                                     LENGTH,
                                     LENGTH + 1U,
                                     (LENGTH * 2U) + 3U};
    for (unsigned int d = 0U; d < 7U; ++d)
    {
        rb.Skip(deltas[d]);
        ref_rp = (ref_rp + deltas[d]) % LENGTH;

        const unsigned int ref_avail = (ref_rp > ref_wp)
                                               ? ((LENGTH - ref_rp) + ref_wp)
                                               : (ref_wp - ref_rp);
        if (rb.Available() != ref_avail)
        {
            return 10;
        }
    }

    return 0;
}

template<class T>
static int VerifyElementType(void)
{
    RingBuffer<13, T> rb;
    for (unsigned int i = 0U; i < 12U; ++i)
    {
        rb.Append(static_cast<T>(i + 1U));
        if (rb.Overrun())
        {
            return 11;
        }
    }
    rb.Append(static_cast<T>(99U));
    if (!rb.Overrun() || rb.Available() != 12U)
    {
        return 12;
    }
    Block<T> blk = rb.Read(12U);
    if (blk.Length() != 12U || blk.ElementSize() != sizeof(T))
    {
        return 13;
    }
    for (unsigned int i = 0U; i < 12U; ++i)
    {
        if (blk.At(i) != static_cast<T>(i + 1U))
        {
            return 14;
        }
    }
    rb.Skip(12U);
    if (rb.Available() != 0U)
    {
        return 15;
    }
    return 0;
}

int main(void)
{
    if (VerifyModel<1>() != 0)
    {
        return 1;
    }
    if (VerifyModel<2>() != 0)
    {
        return 2;
    }
    if (VerifyModel<3>() != 0)
    {
        return 3;
    }
    if (VerifyModel<17>() != 0)
    {
        return 4;
    }
    if (VerifyModel<32>() != 0)
    {
        return 5;
    }
    if (VerifyModel<100>() != 0)
    {
        return 6;
    }
    if (VerifyModel<256>() != 0)
    {
        return 7;
    }
    if (VerifyModel<1000>() != 0)
    {
        return 8;
    }
    if (VerifyElementType<unsigned char>() != 0)
    {
        return 9;
    }
    if (VerifyElementType<unsigned short>() != 0)
    {
        return 10;
    }
    if (VerifyElementType<int>() != 0)
    {
        return 11;
    }
    if (VerifyElementType<double>() != 0)
    {
        return 12;
    }
    return 0;
}
