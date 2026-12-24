#pragma once

#include <string>
#include <vector>

constexpr int NUM_K   = 2; // liczba kasjerów
constexpr int NUM_DKB = 1; // liczba DKB
constexpr int NUM_DKI = 1; // liczba DKI
constexpr int NUM_DKZ = 1; // liczba DKZ
constexpr int NUM_EKH = 1; // liczba EKH
constexpr int NUM_B   = 2; // liczba biletomatów

// Domyślne parametry symulacji (w Etapie 1 będą nadpisywane z walidowanego wejścia)
constexpr int DEFAULT_N  = 20; // maksymalna liczba osób w budynku
constexpr int DEFAULT_L1 = 10; // dzienny limit przyjęć DKB
constexpr int DEFAULT_L2 = 12; // dzienny limit przyjęć DKZ
constexpr int DEFAULT_L3 = 20; // dzienny limit przyjęć EKH
constexpr int DEFAULT_TP = 8;  // godzina otwarcia banku (Tp)
constexpr int DEFAULT_TK = 16; // godzina zamknięcia banku (Tk)

// Rozkład prawdopodobieństwa wyboru stanowiska przez przychodzących klientów
constexpr double ILOSC_K   = 0.60; // 60% -> Kasa
constexpr double ILOSC_DKI = 0.20; // 20% -> DKI
constexpr double ILOSC_DKZ = 0.10; // 10% -> DKZ
constexpr double ILOSC_EKH = 0.10; // 10% -> EKH
constexpr double ILOSC_DKB = 0.00; // 0% bezpośrednio (klienci kierowani przez DKI)

constexpr double PROB_VIP          = 0.005; // ok. 0,5% klientów VIP
constexpr double PROB_DKI_REFERRAL = 0.10;  // ok. 10% klientów DKI kierowanych dalej
constexpr double PROB_CASHIER_FEE  = 0.10;  // ok. 10% klientów DKB/DKZ/EKH kierowanych do kasy

enum class StationType : int
{
    Kasa = 0,
    DKI  = 1,
    DKB  = 2,
    DKZ  = 3,
    EKH  = 4,
    COUNT = 5
};

inline const char* StationName(StationType station)
{
    switch (station)
    {
        case StationType::Kasa: return "Kasa";
        case StationType::DKI:  return "DKI";
        case StationType::DKB:  return "DKB";
        case StationType::DKZ:  return "DKZ";
        case StationType::EKH:  return "EKH";
        case StationType::COUNT: return "UNKNOWN";
    }
    return "UNKNOWN";
}

struct BankConfig
{
    int maxInBuilding = DEFAULT_N;          // N
    int ticketThresholdK = DEFAULT_N / 2;   // K >= N/2
    int limitDKB = DEFAULT_L1;              // L1
    int limitDKZ = DEFAULT_L2;              // L2
    int limitEKH = DEFAULT_L3;              // L3
    int openHour = DEFAULT_TP;              // Tp
    int closeHour = DEFAULT_TK;             // Tk
    int secondsPerHour = 10;                // Skala czasu symulacji
    int maxConcurrentClients = 0;           // maksymalna liczba procesów na raz
};

struct Proc
{
    int num;
    std::string path;
    std::string name;
};

inline const std::vector<Proc>& GetStaffProcesses()
{
    static const std::vector<Proc> staff = {
        { NUM_K,   "./Kasjer",    "Kasjer"    },
        { NUM_DKB, "./DKB",       "DKB"       },
        { NUM_DKI, "./DKI",       "DKI"       },
        { NUM_DKZ, "./DKZ",       "DKZ"       },
        { NUM_EKH, "./EKH",       "EKH"       },
        { NUM_B,   "./Biletomat", "Biletomat" }
    };
    return staff;
}
