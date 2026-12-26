#pragma once

// Elapsed time multiplied by a new wind speed would displace the entire sky
// at once. Integrate in double precision and wrap only for texture lookup.
struct FCampusCloudMotion
{
    double Bearing=.394;
    double Travel=0.;

    void Advance(double DeltaSeconds, double Rain)
    {
        Bearing+=DeltaSeconds*(.00043+.00113*Rain);
        Travel+=DeltaSeconds*(.91+1.84*Rain);
    }
};
