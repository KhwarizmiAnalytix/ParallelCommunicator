
#include "bounding_box.h"

#include <cassert>
#include <cmath>

namespace parallel_communicator
{
// ---------------------------------------------------------------------------
namespace
{
inline int Floor(double x)
{
    int i = static_cast<int>(x);
    return i - (i > x);
}
};  // namespace

// ---------------------------------------------------------------------------
void bounding_box::AddPoint(double px, double py, double pz)
{
    double p[3];
    p[0] = px;
    p[1] = py;
    p[2] = pz;
    this->AddPoint(p);
}

// ---------------------------------------------------------------------------
void bounding_box::AddPoint(double p[3])
{
    int i;
    for (i = 0; i < 3; i++)
    {
        if (p[i] < this->MinPnt[i])
        {
            this->MinPnt[i] = p[i];
        }

        if (p[i] > this->MaxPnt[i])
        {
            this->MaxPnt[i] = p[i];
        }
    }
}

// ---------------------------------------------------------------------------
void bounding_box::AddBox(const bounding_box& bbox)
{
    double bds[6];
    bbox.GetBounds(bds);
    this->AddBounds(bds);
}

// ---------------------------------------------------------------------------
void bounding_box::AddBounds(const double bounds[6])
{
    bool this_valid  = (this->IsValid() != 0);
    bool other_valid = (bounding_box::IsValid(bounds) != 0);

    if (!other_valid)
    {
        return;
    }

    if (other_valid && !this_valid)
    {
        this->SetBounds(bounds);
        return;
    }

    if (bounds[0] < this->MinPnt[0])
    {
        this->MinPnt[0] = bounds[0];
    }

    if (bounds[1] > this->MaxPnt[0])
    {
        this->MaxPnt[0] = bounds[1];
    }

    if (bounds[2] < this->MinPnt[1])
    {
        this->MinPnt[1] = bounds[2];
    }

    if (bounds[3] > this->MaxPnt[1])
    {
        this->MaxPnt[1] = bounds[3];
    }

    if (bounds[4] < this->MinPnt[2])
    {
        this->MinPnt[2] = bounds[4];
    }

    if (bounds[5] > this->MaxPnt[2])
    {
        this->MaxPnt[2] = bounds[5];
    }
}

// ---------------------------------------------------------------------------
void bounding_box::SetBounds(
    double xMin, double xMax, double yMin, double yMax, double zMin, double zMax)
{
    this->MinPnt[0] = xMin;
    this->MaxPnt[0] = xMax;
    this->MinPnt[1] = yMin;
    this->MaxPnt[1] = yMax;
    this->MinPnt[2] = zMin;
    this->MaxPnt[2] = zMax;
}

// ---------------------------------------------------------------------------
void bounding_box::SetMinPoint(double x, double y, double z)
{
    this->MinPnt[0] = x;
    if (x > this->MaxPnt[0])
    {
        this->MaxPnt[0] = x;
    }

    this->MinPnt[1] = y;
    if (y > this->MaxPnt[1])
    {
        this->MaxPnt[1] = y;
    }

    this->MinPnt[2] = z;
    if (z > this->MaxPnt[2])
    {
        this->MaxPnt[2] = z;
    }
}

// ---------------------------------------------------------------------------
void bounding_box::SetMaxPoint(double x, double y, double z)
{
    this->MaxPnt[0] = x;
    if (x < this->MinPnt[0])
    {
        this->MinPnt[0] = x;
    }

    this->MaxPnt[1] = y;
    if (y < this->MinPnt[1])
    {
        this->MinPnt[1] = y;
    }

    this->MaxPnt[2] = z;
    if (z < this->MinPnt[2])
    {
        this->MinPnt[2] = z;
    }
}

// ---------------------------------------------------------------------------
void bounding_box::Inflate(double delX, double delY, double delZ)
{
    this->MinPnt[0] -= delX;
    this->MaxPnt[0] += delX;
    this->MinPnt[1] -= delY;
    this->MaxPnt[1] += delY;
    this->MinPnt[2] -= delZ;
    this->MaxPnt[2] += delZ;
}

// ---------------------------------------------------------------------------
void bounding_box::Inflate(double delta)
{
    this->Inflate(delta, delta, delta);
}

// ---------------------------------------------------------------------------
// Adjust bounding box so that it contains a non-zero volume.  Note that zero
// widths are expanded by the arbitrary 1% of the maximum width. If all
// edge widths are zero, then the box is expanded by 0.5 in each direction.
void bounding_box::Inflate()
{
    // First determine the maximum length of the side of the bounds. Keep track
    // of zero width sides of the bounding box.
    int    nonZero[3], maxIdx = (-1);
    double w, max             = 0.0;
    for (int i = 0; i < 3; ++i)
    {
        if ((w = (this->MaxPnt[i] - this->MinPnt[i])) > max)
        {
            max    = w;
            maxIdx = i;
        }
        nonZero[i] = (w > 0.0 ? 1 : 0);
    }

    // If the bounding box is degenerate, then bump out to arbitrary size.
    if (maxIdx < 0)
    {
        this->Inflate(0.5);
    }
    else  // any zero width sides are bumped out 1% of max side
    {
        double delta;
        for (int i = 0; i < 3; ++i)
        {
            if (!nonZero[i])
            {
                delta = 0.005 * max;
                this->MinPnt[i] -= delta;
                this->MaxPnt[i] += delta;
            }
        }
    }
}

// ---------------------------------------------------------------------------
int bounding_box::IntersectBox(const bounding_box& bbox)
{
    // if either box is not valid don't do the operation
    if (!(this->IsValid() && bbox.IsValid()))
    {
        return 0;
    }

    bool   intersects;
    double pMin[3], pMax[3];
    for (unsigned i = 0; i < 3; i++)
    {
        intersects = false;
        if ((bbox.MinPnt[i] >= this->MinPnt[i]) && (bbox.MinPnt[i] <= this->MaxPnt[i]))
        {
            intersects = true;
            pMin[i]    = bbox.MinPnt[i];
        }
        else if ((this->MinPnt[i] >= bbox.MinPnt[i]) && (this->MinPnt[i] <= bbox.MaxPnt[i]))
        {
            intersects = true;
            pMin[i]    = this->MinPnt[i];
        }
        if ((bbox.MaxPnt[i] >= this->MinPnt[i]) && (bbox.MaxPnt[i] <= this->MaxPnt[i]))
        {
            intersects = true;
            pMax[i]    = bbox.MaxPnt[i];
        }
        else if ((this->MaxPnt[i] >= bbox.MinPnt[i]) && (this->MaxPnt[i] <= bbox.MaxPnt[i]))
        {
            intersects = true;
            pMax[i]    = this->MaxPnt[i];
        }
        if (!intersects)
        {
            return 0;
        }
    }

    // OK they did intersect - set the box to be the result
    for (unsigned i = 0; i < 3; i++)
    {
        this->MinPnt[i] = pMin[i];
        this->MaxPnt[i] = pMax[i];
    }
    return 1;
}

// ---------------------------------------------------------------------------
int bounding_box::Intersects(const bounding_box& bbox) const
{
    // if either box is not valid they don't intersect
    if (!(this->IsValid() && bbox.IsValid()))
    {
        return 0;
    }
    int i;
    for (i = 0; i < 3; i++)
    {
        if ((bbox.MinPnt[i] >= this->MinPnt[i]) && (bbox.MinPnt[i] <= this->MaxPnt[i]))
        {
            continue;
        }
        if ((this->MinPnt[i] >= bbox.MinPnt[i]) && (this->MinPnt[i] <= bbox.MaxPnt[i]))
        {
            continue;
        }
        if ((bbox.MaxPnt[i] >= this->MinPnt[i]) && (bbox.MaxPnt[i] <= this->MaxPnt[i]))
        {
            continue;
        }
        if ((this->MaxPnt[i] >= bbox.MinPnt[i]) && (this->MaxPnt[i] <= bbox.MaxPnt[i]))
        {
            continue;
        }
        return 0;
    }
    return 1;
}

// ---------------------------------------------------------------------------
int bounding_box::Contains(const bounding_box& bbox) const
{
    // if either box is not valid or they don't intersect
    if (!this->Intersects(bbox))
    {
        return 0;
    }
    const double* pt = bbox.GetMinPoint();
    if (!this->ContainsPoint(pt[0], pt[1], pt[2]))
    {
        return 0;
    }
    pt = bbox.GetMaxPoint();
    if (!this->ContainsPoint(pt[0], pt[1], pt[2]))
    {
        return 0;
    }
    return 1;
}

// ---------------------------------------------------------------------------
double bounding_box::GetMaxLength() const
{
    double l[3];
    this->GetLengths(l);
    if (l[0] > l[1])
    {
        if (l[0] > l[2])
        {
            return l[0];
        }
        return l[2];
    }
    else if (l[1] > l[2])
    {
        return l[1];
    }
    return l[2];
}

// ---------------------------------------------------------------------------
double bounding_box::GetDiagonalLength() const
{
    assert("pre: not_empty" && this->IsValid());

    double l[3];
    this->GetLengths(l);

    return sqrt(l[0] * l[0] + l[1] * l[1] + l[2] * l[2]);
}

// ---------------------------------------------------------------------------
// Description:
// Scale each dimension of the box by some given factor.
// If the box is not valid, it stays unchanged.
// If the scalar factor is negative, bounds are flipped: for example,
// if (xMin,xMax)=(-2,4) and sx=-3, (xMin,xMax) becomes (-12,6).
void bounding_box::Scale(double sx, double sy, double sz)
{
    if (this->IsValid())
    {
        if (sx >= 0.0)
        {
            this->MinPnt[0] *= sx;
            this->MaxPnt[0] *= sx;
        }
        else
        {
            double tmp      = this->MinPnt[0];
            this->MinPnt[0] = sx * this->MaxPnt[0];
            this->MaxPnt[0] = sx * tmp;
        }

        if (sy >= 0.0)
        {
            this->MinPnt[1] *= sy;
            this->MaxPnt[1] *= sy;
        }
        else
        {
            double tmp      = this->MinPnt[1];
            this->MinPnt[1] = sy * this->MaxPnt[1];
            this->MaxPnt[1] = sy * tmp;
        }

        if (sz >= 0.0)
        {
            this->MinPnt[2] *= sz;
            this->MaxPnt[2] *= sz;
        }
        else
        {
            double tmp      = this->MinPnt[2];
            this->MinPnt[2] = sz * this->MaxPnt[2];
            this->MaxPnt[2] = sz * tmp;
        }
    }
}

// ---------------------------------------------------------------------------
void bounding_box::Scale(double s[3])
{
    this->Scale(s[0], s[1], s[2]);
}

// ---------------------------------------------------------------------------
void bounding_box::ScaleAboutCenter(double s)
{
    this->ScaleAboutCenter(s, s, s);
}

// ---------------------------------------------------------------------------
// Scale the box around the bounding box center point.
void bounding_box::ScaleAboutCenter(double sx, double sy, double sz)
{
    if (this->IsValid())
    {
        double center[3];
        this->GetCenter(center);

        this->MinPnt[0] = center[0] + sx * (this->MinPnt[0] - center[0]);
        this->MaxPnt[0] = center[0] + sx * (this->MaxPnt[0] - center[0]);

        this->MinPnt[1] = center[1] + sy * (this->MinPnt[1] - center[1]);
        this->MaxPnt[1] = center[1] + sy * (this->MaxPnt[1] - center[1]);

        this->MinPnt[2] = center[2] + sz * (this->MinPnt[2] - center[2]);
        this->MaxPnt[2] = center[2] + sz * (this->MaxPnt[2] - center[2]);
    }
}

// ---------------------------------------------------------------------------
void bounding_box::ScaleAboutCenter(double s[3])
{
    this->ScaleAboutCenter(s[0], s[1], s[2]);
}

// ---------------------------------------------------------------------------
// Compute the number of divisions given the current bounding box and a
// target number of buckets/bins. Note that degenerate bounding boxes (i.e.,
// one or more of the edges are zero length) are handled properly.
int64_t bounding_box::ComputeDivisions(int64_t totalBins, double bounds[6], int divs[3]) const
{
    // This will always produce at least one bin
    totalBins = (totalBins <= 0 ? 1 : totalBins);

    // First determine the maximum length of the side of the bounds. Keep track
    // of zero width sides of the bounding box.
    int    numNonZero = 0, nonZero[3], maxIdx = (-1);
    double max = 0.0, lengths[3];
    this->GetLengths(lengths);

    // Use a finite tolerance when detecting zero width sides to ensure that
    // numerical noise doesn't cause an explosion later on. We'll consider any
    // length that's less than 0.1% of the average length to be zero:
    double       totLen                 = lengths[0] + lengths[1] + lengths[2];
    const double zeroDetectionTolerance = totLen * (0.001 / 3.);

    for (int i = 0; i < 3; ++i)
    {
        if (lengths[i] > max)
        {
            maxIdx = i;
            max    = lengths[i];
        }
        if (lengths[i] > zeroDetectionTolerance)
        {
            nonZero[i] = 1;
            numNonZero++;
        }
        else
        {
            nonZero[i] = 0;
        }
    }

    // If the bounding box is degenerate, then one bin of arbitrary size
    if (numNonZero < 1)
    {
        divs[0] = divs[1] = divs[2] = 1;
        bounds[0]                   = this->MinPnt[0] - 0.5;
        bounds[1]                   = this->MaxPnt[0] + 0.5;
        bounds[2]                   = this->MinPnt[1] - 0.5;
        bounds[3]                   = this->MaxPnt[1] + 0.5;
        bounds[4]                   = this->MinPnt[2] - 0.5;
        bounds[5]                   = this->MaxPnt[2] + 0.5;
        return 1;
    }

    // Okay we need to compute the divisions roughly in proportion to the
    // bounding box edge lengths.  The idea is to make the bins as close to a
    // cube as possible. Ensure that the number of divisions is valid.
    double f = static_cast<double>(totalBins);
    f /= (nonZero[0] ? (lengths[0] / totLen) : 1.0);
    f /= (nonZero[1] ? (lengths[1] / totLen) : 1.0);
    f /= (nonZero[2] ? (lengths[2] / totLen) : 1.0);
    f = pow(f, (1.0 / static_cast<double>(numNonZero)));

    for (int i = 0; i < 3; ++i)
    {
        divs[i] = (nonZero[i] ? Floor(f * lengths[i] / totLen) : 1);
        divs[i] = (divs[i] < 1 ? 1 : divs[i]);
    }

    // Now compute the final bounds, making sure it is a non-zero volume.
    double delta = 0.5 * lengths[maxIdx] / static_cast<double>(divs[maxIdx]);
    for (int i = 0; i < 3; ++i)
    {
        if (nonZero[i])
        {
            bounds[2 * i]     = this->MinPnt[i];
            bounds[2 * i + 1] = this->MaxPnt[i];
        }
        else
        {
            bounds[2 * i]     = this->MinPnt[i] - delta;
            bounds[2 * i + 1] = this->MaxPnt[i] + delta;
        }
    }
    return static_cast<int64_t>(divs[0]) * divs[1] * divs[2];
}

// ---------------------------------------------------------------------------
// Description:
// Intersect this box with the half space defined by plane.
// Returns 1 if there is intersection---which implies that the box has been
// Modified Returns 0 otherwise The algorithm:
//   Because the change can only happens in one axis aligned direction,
//   we first figure out which direction it is (stored in dir), then
//   update the bounding interval in that direction based on intersection
//   of the plane with the four edges

}  // namespace parallel_communicator