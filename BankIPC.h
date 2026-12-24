#pragma once
#include "Globals.h"
#include <sys/types.h>

constexpr int NUM_STATIONS = 5; // Kasa, DKI, DKB, DKZ, EKH

enum SemIndex : unsigned short
{
    SEM_SHM_MUTEX       = 0,    // start: 1 (ochrona BankState)
    SEM_BUILDING        = 1,    // start: config.maxInBuilding (N)
    SEM_LOG_MUTEX       = 2,    // start: 1 (logi + raport + kolorowy)
    SEM_BILETOMAT1_WAKE = 3,    // start: 0 (budzenie Biletomatu 1)
    SEM_BILETOMAT2_WAKE = 4,    // start: 0 (budzenie Biletomatu 2)
    SEM_COUNT           = 5
};

enum class BiletomatState : int
{
    SLEEPING = 0, // śpi na swoim semaforze WAKE
    OPEN     = 1, // przyjmuje nowych klientów
    CLOSING  = 2  // nie przyjmuje nowych, kończy obsługę już stojących w kolejce
};

constexpr long KLIENT_RETURN_FROM_CASHIER = 1; // wraca z Kasy po opłacie -> bez kolejki
constexpr long KLIENT_VIP                 = 2; // VIP (~0,5%) -> przed zwykłymi
constexpr long KLIENT_NORMAL              = 3; // zwykły klient (FIFO)

struct BankState
{
    BankConfig config; // kopia zwalidowanej konfiguracji z CLI

    int errorQueueId; // msgid kolejki błędów

    int semId;
    int biletQueueId[NUM_B];            // kolejki żądań do Biletomatu 0 i 1
    int stationQueueId[NUM_STATIONS];   // [0]=Kasa (wspólna dla 2 kasjerów), [1..4]=DKI,DKB,DKZ,EKH
    int biletReplyQueueId;              // odpowiedzi z biletomatów (mtype = clientPid)
    int serviceReplyQueueId;            // odpowiedzi ze stanowisk  (mtype = clientPid)

    bool bankOpen;        // trwa Tp..Tk, nowi klienci mogą wchodzić
    bool closingTime;     // wybiło Tk: brak nowych wejść i brak skierowań do innych stanowisk
    bool evacuation;      // SIGUSR2: wszyscy natychmiast opuszczają budynek
    int currentSimMinute; // bieżąca minuta symulacji (do znaczników czasu w logach)

    int remainingLimit[NUM_STATIONS]; // -1 = bez limitu (Kasa, DKI), L1/L2/L3 dla DKB/DKZ/EKH
    int activeWorkers[NUM_STATIONS];  // start: Kasa=2, reszta=1 (spada po SIGUSR1 / końcu pracy)
    int servedCount[NUM_STATIONS];    // statystyki obsłużonych
    int nextTicketNumber;             // monotoniczny numer kolejnego biletu

    int biletQueueLen[NUM_B]; // aktualna liczba klientów w kolejce do biletomatu
    int biletState[NUM_B];    // wartość z BiletomatState (0=OPEN na starcie, 1=SLEEPING)

    int peopleInBuilding;     // bieżąca liczba osób w budynku
    int totalClientsSpawned;
    int totalClientsServed;
    int totalClientsRejected;
};

enum class TicketRejectReason : int
{
    NONE            = 0,
    LIMIT_EXHAUSTED = 1,
    STATION_CLOSED  = 2,
    BANK_CLOSED     = 3,
    EVACUATION      = 4
};

struct TicketRequestMsg
{
    long mType;
    pid_t clientPid;
    int targetStation;
    bool isVip;
    int age;
};

struct TicketReplyMsg
{
    long mType;
    bool granted;
    int ticketNumber;
    int assignedStation;
    int rejectReason;
};

enum class ServiceResult : int
{
    DONE                    = 0,
    REFERRED_TO_STATION      = 1,
    GO_TO_CASHIER           = 2,
    REJECTED_WORKER_LEFT    = 3,
    EVACUATED               = 4
};

struct ServiceRequestMsg
{
    long mType;
    pid_t clientPid;
    int ticketNumber;
    bool isVip;
    bool isFeePayment;
    bool isReturnAfterFee;
    int issuedByStation;
};

struct ServiceReplyMsg
{
    long mType;
    int result;
    int nextStation;
    int nextTicketNumber;
};