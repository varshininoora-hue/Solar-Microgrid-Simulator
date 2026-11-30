#include <iostream>
#include <iomanip>
#include <vector>
#include <string>
#include <fstream>
#include <stdexcept>
#include <algorithm>

using namespace std;

// Abstract Base Class: EnergyNode
class EnergyNode {
protected:
    string nodeId;
    double maxPowerKW;

public:
    EnergyNode(const string& id, double maxP) : nodeId(id), maxPowerKW(maxP) {}
    virtual ~EnergyNode() {}

    string getId() const { return nodeId; }
    double getMaxPower() const { return maxPowerKW; }

    // Pure virtual function for runtime polymorphism
    virtual void update(int hour) = 0;
};

// Derived Class 1: SolarArray
class SolarArray : public EnergyNode {
private:
    double panelArea;
    double efficiency;
    double currentOutputKW;
    double solarFactor[24] = {
        0.00, 0.00, 0.00, 0.00, 0.00, 0.05,
        0.15, 0.35, 0.55, 0.75, 0.90, 1.00,
        0.95, 0.85, 0.65, 0.45, 0.25, 0.12,
        0.03, 0.00, 0.00, 0.00, 0.00, 0.00
    };

public:
    SolarArray(const string& id, double capacityKW, double area = 40.0, double eff = 0.20)
        : EnergyNode(id, capacityKW), panelArea(area), efficiency(eff), currentOutputKW(0.0) {
        if (capacityKW <= 0.0) {
            throw invalid_argument("Solar capacity must be positive!");
        }
    }

    void update(int hour) override {
        if (hour >= 0 && hour < 24) {
            currentOutputKW = maxPowerKW * solarFactor[hour];
        }
    }

    double getPower(int hour) {
        update(hour);
        return currentOutputKW;
    }
};

// Derived Class 2: BatteryBank
class BatteryBank : public EnergyNode {
private:
    double capacityKWh;
    double currentSoC_KWh;
    double roundTripEff;
    double minSoCFraction;
    double maxSoCFraction;

public:
    BatteryBank(const string& id, double capKWh, double initialSoC_KWh, double maxRateKW, double eff = 0.90)
        : EnergyNode(id, maxRateKW), capacityKWh(capKWh), currentSoC_KWh(initialSoC_KWh),
          roundTripEff(eff), minSoCFraction(0.20), maxSoCFraction(0.95) {
        if (capKWh <= 0.0 || initialSoC_KWh < 0.0 || initialSoC_KWh > capKWh) {
            throw invalid_argument("Invalid battery capacity or initial State of Charge!");
        }
    }

    void update(int hour) override {
        (void)hour; // State updated dynamically via charge/discharge calls
    }

    // Charge battery within safe 20%-95% SoC bounds; returns excess kW
    double charge(double surplusKW) {
        double maxAllowedKWh = capacityKWh * maxSoCFraction;
        if (currentSoC_KWh >= maxAllowedKWh) return surplusKW;

        double roomKWh = maxAllowedKWh - currentSoC_KWh;
        double maxInputKW = roomKWh / roundTripEff;
        double actualChargeKW = min({surplusKW, maxInputKW, maxPowerKW});

        currentSoC_KWh += actualChargeKW * roundTripEff;
        return surplusKW - actualChargeKW;
    }

    // Discharge battery within safe 20%-95% SoC bounds; returns supplied kW
    double discharge(double deficitKW) {
        double minAllowedKWh = capacityKWh * minSoCFraction;
        if (currentSoC_KWh <= minAllowedKWh) return 0.0;

        double availableKWh = currentSoC_KWh - minAllowedKWh;
        double maxOutputKW = availableKWh * roundTripEff;
        double actualDischargeKW = min({deficitKW, maxOutputKW, maxPowerKW});

        currentSoC_KWh -= actualDischargeKW / roundTripEff;
        return actualDischargeKW;
    }

    double getSoCPercent() const { return (currentSoC_KWh / capacityKWh) * 100.0; }
    double getSoCKWh() const { return currentSoC_KWh; }
    double getCapacityKWh() const { return capacityKWh; }
};

// Derived Class 3: LoadNode
class LoadNode : public EnergyNode {
private:
    int priority; // 1 = Critical, 2 = Essential, 3 = Non-Critical
    double currentDemandKW;
    bool active;
    double hourlyFactor[24] = {
        0.55, 0.58, 0.62, 0.64, 0.65, 0.73,
        0.82, 0.85, 0.80, 0.64, 0.55, 0.49,
        0.47, 0.47, 0.51, 0.58, 0.73, 0.91,
        1.00, 0.96, 0.82, 0.73, 0.69, 0.67
    };

public:
    LoadNode(const string& id, double peakKW, int prio)
        : EnergyNode(id, peakKW), priority(prio), currentDemandKW(0.0), active(true) {
        if (prio < 1 || prio > 3) {
            throw invalid_argument("Priority must be between 1 and 3!");
        }
    }

    void update(int hour) override {
        active = true;
        if (hour >= 0 && hour < 24) {
            currentDemandKW = maxPowerKW * hourlyFactor[hour];
        }
    }

    void shedLoad() {
        active = false;
        currentDemandKW = 0.0;
    }

    double getDemand() const { return active ? currentDemandKW : 0.0; }
    int getPriority() const { return priority; }
};

// Controller Class: MicrogridController
class MicrogridController {
private:
    SolarArray* solar;
    BatteryBank* battery;
    vector<LoadNode> loads;

    double totalSolarKWh = 0.0;
    double totalLoadKWh = 0.0;
    double totalChargeKWh = 0.0;
    double totalDischargeKWh = 0.0;
    double totalGridImportKWh = 0.0;
    double totalGridExportKWh = 0.0;
    ofstream csvFile;

public:
    MicrogridController(SolarArray* s, BatteryBank* b, const string& csvFilename = "microgrid_log.csv")
        : solar(s), battery(b) {
        csvFile.open(csvFilename);
        if (csvFile.is_open()) {
            csvFile << "Hour,Solar_kW,Load_kW,Net_kW,Battery_kW,SoC_Pct,GridImport_kW,GridExport_kW,Mode\n";
        }
    }

    ~MicrogridController() {
        if (csvFile.is_open()) csvFile.close();
    }

    void addLoad(const LoadNode& load) {
        loads.push_back(load);
    }

    double getTotalDemand() const {
        double sum = 0.0;
        for (const auto& l : loads) {
            sum += l.getDemand();
        }
        return sum;
    }

    void balanceStep(int hr) {
        // Polymorphic updates via base pointers
        vector<EnergyNode*> nodes = { solar, battery };
        for (auto& l : loads) nodes.push_back(&l);
        for (auto* node : nodes) node->update(hr);

        double solarKW = solar->getPower(hr);
        double demandKW = getTotalDemand();
        double netKW = solarKW - demandKW;

        double battFlowKW = 0.0;
        double gridImpKW = 0.0;
        double gridExpKW = 0.0;
        string mode;

        if (netKW >= 0.0) {
            double excess = battery->charge(netKW);
            double charged = netKW - excess;
            battFlowKW = charged;
            gridExpKW = excess;
            totalChargeKWh += charged;
            mode = (charged > 0.01) ? "CHARGING" : "EXPORTING";
        } else {
            double deficit = -netKW;
            double supplied = battery->discharge(deficit);
            battFlowKW = -supplied;
            totalDischargeKWh += supplied;

            double remaining = deficit - supplied;
            if (remaining > 0.01) {
                // Priority-3 non-critical load shedding before grid import
                for (auto& l : loads) {
                    if (l.getPriority() == 3 && remaining > 0.01) {
                        double shed = min(l.getDemand(), remaining);
                        l.shedLoad();
                        remaining -= shed;
                        demandKW -= shed;
                    }
                }
            }
            gridImpKW = max(0.0, remaining);
            mode = (supplied > 0.01 && gridImpKW > 0.01) ? "DEFICIT/IMP"
                 : (supplied > 0.01) ? "DISCHARGING"
                 : "GRID IMPORT";
        }

        totalSolarKWh += solarKW;
        totalLoadKWh += demandKW;
        totalGridImportKWh += gridImpKW;
        totalGridExportKWh += gridExpKW;

        cout << setw(2) << setfill('0') << hr << ":00" << setfill(' ') << " | "
             << setw(5) << fixed << setprecision(1) << solarKW << " | "
             << setw(4) << demandKW << " | "
             << setw(5) << showpos << netKW << noshowpos << " | "
             << setw(7) << showpos << battFlowKW << noshowpos << " | "
             << setw(4) << setprecision(0) << battery->getSoCPercent() << "%" << " | "
             << setw(7) << setprecision(1) << gridImpKW << " | "
             << setw(7) << gridExpKW << " | "
             << mode << "\n";

        if (csvFile.is_open()) {
            csvFile << hr << "," << solarKW << "," << demandKW << "," << netKW << ","
                    << battFlowKW << "," << battery->getSoCPercent() << ","
                    << gridImpKW << "," << gridExpKW << "," << mode << "\n";
        }
    }

    void run24HourSimulation() {
        cout << "=================================================================================\n";
        cout << "               SOLAR MICROGRID ENERGY BALANCING SIMULATOR (C++17)                \n";
        cout << "=================================================================================\n";
        cout << "Hour  | Solar | Load | Net   | Battery | SoC   | Import  | Export  | Mode\n";
        cout << "---------------------------------------------------------------------------------\n";
        for (int h = 0; h < 24; h++) {
            balanceStep(h);
        }
        cout << "---------------------------------------------------------------------------------\n";
        cout << "\n===== 24-HOUR DAILY ENERGY SUMMARY =====\n";
        cout << fixed << setprecision(2);
        cout << "Total Solar Generation   : " << totalSolarKWh << " kWh\n";
        cout << "Total Load Served        : " << totalLoadKWh << " kWh\n";
        cout << "Total Battery Charged    : " << totalChargeKWh << " kWh\n";
        cout << "Total Battery Discharged : " << totalDischargeKWh << " kWh\n";
        cout << "Total Grid Import        : " << totalGridImportKWh << " kWh\n";
        cout << "Total Grid Export        : " << totalGridExportKWh << " kWh\n";
        cout << "Final Battery SoC        : " << battery->getSoCKWh() << " / "
             << battery->getCapacityKWh() << " kWh (" << battery->getSoCPercent() << "%)\n";
        double autonomy = (totalLoadKWh > 0.0) ? ((1.0 - totalGridImportKWh / totalLoadKWh) * 100.0) : 100.0;
        cout << "Grid Independence        : " << autonomy << " %\n";
        cout << "=================================================================================\n";
    }
};

int main() {
    try {
        SolarArray solar("SOLAR-01", 9.0);          // 9.0 kW peak PV array
        BatteryBank battery("BATT-01", 20.0, 14.0, 4.0); // 20 kWh capacity, 14 kWh (70%) initial SoC, 4 kW max rate

        MicrogridController controller(&solar, &battery, "microgrid_log.csv");
        controller.addLoad(LoadNode("LOAD-CRIT", 2.2, 1)); // Priority 1: Critical Loads
        controller.addLoad(LoadNode("LOAD-ESS",  2.3, 2)); // Priority 2: Essential Loads
        controller.addLoad(LoadNode("LOAD-NONC", 1.0, 3)); // Priority 3: Non-Critical Loads

        controller.run24HourSimulation();
    } catch (const exception& ex) {
        cerr << "[Configuration Error] " << ex.what() << endl;
        return 1;
    }
    return 0;
}
