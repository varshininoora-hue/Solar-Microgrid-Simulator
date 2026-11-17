#include <iostream>
#include <iomanip>
#include <vector>
#include <algorithm> // Required for min() function

using namespace std;

int main() {
    cout << "===== SOLAR MICROGRID ENERGY BALANCING SIMULATOR =====\n\n";

    // --- Inputs ---
    double solarCapacity, batteryCap, soc, maxPower, eff;
    cout << "Enter Solar Capacity (kW) e.g. 8: ";
    cin >> solarCapacity;
    cout << "Enter Battery Capacity (kWh) e.g. 20: ";
    cin >> batteryCap;
    cout << "Enter Initial Battery SOC (kWh) e.g. 10: ";
    cin >> soc;
    cout << "Enter Max Charge/Discharge Power (kW) e.g. 5: ";
    cin >> maxPower;
    eff = 0.9; // Battery efficiency 90%

    // Default 24h profiles - factor 0 to 1 for each hour (bell curve)
    double solarFactor[24] = {0, 0, 0, 0, 0, 0.05, 0.15, 0.35, 0.55, 0.75, 0.90, 1.0, 
                              0.95, 0.85, 0.65, 0.45, 0.25, 0.12, 0.03, 0, 0, 0, 0, 0};
    
    // Load in kW - morning + evening peak
    double load[24] = {3.0, 3.2, 3.4, 3.5, 3.6, 4.0, 4.5, 4.7, 4.4, 3.5, 3.0, 2.7, 
                       2.6, 2.6, 2.8, 3.2, 4.0, 5.0, 5.5, 5.3, 4.5, 4.0, 3.8, 3.7};

    double totalSolar = 0, totalLoad = 0, totalImport = 0, totalExport = 0;
    double totalCharge = 0, totalDischarge = 0;

    cout << "\nHour | Solar | Load | Net   | Battery | SOC   | Grid Imp | Grid Exp | Mode\n";
    cout << "-------------------------------------------------------------------------------\n";

    for (int h = 0; h < 24; h++) {
        double solar = solarCapacity * solarFactor[h];
        double ld = load[h];
        double net = solar - ld; // + surplus, - deficit
        double battPower = 0;    // + charging, - discharging
        double gridImport = 0, gridExport = 0;
        string mode;

        if (net > 0) {
            // SURPLUS: Charge battery first, then export
            double canCharge = (batteryCap - soc) / eff;
            double charge = min({net, canCharge, maxPower});
            soc += charge * eff;
            battPower = charge;
            totalCharge += charge;
            gridExport = net - charge;
            mode = (charge > 0) ? "Charging" : "Exporting";
        } else {
            // DEFICIT: Discharge battery first, then import
            double need = -net;
            double canDischarge = soc * eff;
            double discharge = min({need, canDischarge, maxPower});
            soc -= discharge / eff;
            battPower = -discharge;
            totalDischarge += discharge;
            gridImport = need - discharge;
            mode = (discharge > 0) ? "Discharging" : "Grid Import";
            if (solar == 0 && discharge == 0) mode = "Night/Grid";
        }

        totalSolar += solar;
        totalLoad += ld;
        totalImport += gridImport;
        totalExport += gridExport;

        cout << setw(2) << h << ":00 | "
             << setw(5) << fixed << setprecision(1) << solar << " | "
             << setw(4) << ld << " | "
             << setw(5) << net << " | "
             << setw(7) << battPower << " | "
             << setw(5) << soc << " | "
             << setw(8) << gridImport << " | "
             << setw(8) << gridExport << " | "
             << mode << "\n";
    }

    cout << "-------------------------------------------------------------------------------\n";
    cout << "\n===== DAILY SUMMARY =====\n";
    cout << "Total Solar Generation : " << totalSolar << " kWh\n";
    cout << "Total Load Consumption : " << totalLoad << " kWh\n";
    cout << "Total Battery Charged  : " << totalCharge << " kWh\n";
    cout << "Total Battery Discharged: " << totalDischarge << " kWh\n";
    cout << "Total Grid Import      : " << totalImport << " kWh\n";
    cout << "Total Grid Export      : " << totalExport << " kWh\n";
    cout << "Final Battery SOC      : " << soc << " kWh / " << batteryCap << " kWh\n";

    double selfConsumption = (totalSolar > 0) ? ((totalSolar - totalExport) / totalSolar * 100) : 0;
    double autonomy = (1 - totalImport / totalLoad) * 100;
    
    cout << "Self-Consumption       : " << selfConsumption << " %\n";
    cout << "Grid Independence      : " << autonomy << " %\n";

    if (totalImport == 0) cout << "\nResult: Fully Self-Sufficient Today!\n";
    else if (autonomy > 60) cout << "\nResult: Good Balancing - Mostly Solar + Battery\n";
    else cout << "\nResult: Need Bigger Solar / Battery\n";

    return 0;
}