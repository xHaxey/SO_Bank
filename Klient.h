#pragma once
#include "Globals.h"
#include "ErrorSender.h"
#include "SharedMemory.h"
#include "SemaphoreSet.h"
#include "Logger.h"
#include "BankIPC.h"
#include <unistd.h>
#include <random>
#include <chrono>

class Opiekun
{
public:
    Opiekun(const Opiekun&) = delete;
    const Opiekun& operator=(const Opiekun&) = delete;
    Opiekun() 
    {
        pthread_mutex_init(&m_mutex, nullptr);

        pthread_cond_init(&m_cond, nullptr);

        int result = pthread_create(&m_thread, nullptr, &ThreadEntry, this);

        if (result == 0)
        {
            m_active = true;
        }
    }

    ~Opiekun() 
    {
        if (m_active)
        {
            pthread_mutex_lock(&m_mutex);

            m_visitDone = true;

            pthread_cond_signal(&m_cond);

            pthread_mutex_unlock(&m_mutex);

            pthread_join(m_thread, nullptr);

            pthread_cond_destroy(&m_cond);
            pthread_mutex_destroy(&m_mutex);
            
            m_active = false;
        }
    }

    static void* ThreadEntry(void* argument)
    {
        Opiekun* opiekun = static_cast<Opiekun*>(argument);
        pthread_mutex_lock(&opiekun->m_mutex);

        while (!opiekun->m_visitDone)
        {
            pthread_cond_wait(&opiekun->m_cond, &opiekun->m_mutex);
        }
        pthread_mutex_unlock(&opiekun->m_mutex);

        return nullptr;
    }

private:
    pthread_t m_thread;
    pthread_mutex_t m_mutex;
    pthread_cond_t m_cond;
    bool m_visitDone = false;
    bool m_active = false;
};

class Klient
{
public:
    Klient(const Klient&) = delete;
    const Klient& operator=(const Klient&) = delete;
    Klient(SharedMemory<BankState>& state,
            ErrorSender& sender,
            SemaphoreSet& sems,
            Logger& logger,
            MessageQueue* biletQueuesIn[2],
            MessageQueue& biletReplyQueue
        ): state(state), sender(sender), sems(sems), logger(logger), biletReplyQueue(biletReplyQueue)
    {
        biletQueues[0] = biletQueuesIn[0];
        biletQueues[1] = biletQueuesIn[1];

        std::random_device rd;
            unsigned int seed = rd()
            ^ static_cast<unsigned int>(getpid())
            ^ static_cast<unsigned int>(std::chrono::steady_clock::now().time_since_epoch().count());

        std::mt19937 rng(seed);

        std::uniform_real_distribution<double> probDist(0.0, 1.0);
        std::uniform_int_distribution<int> minorAgeDist(16,17);
        std::uniform_int_distribution<int> adultAgeDist(18,75);

        isMinor = (probDist(rng) < 0.15); // 15% dzieci w wieku 16-17 lat
        age     = isMinor ? minorAgeDist(rng) : adultAgeDist(rng);
        isVip   = (probDist(rng) < PROB_VIP);

        double r = probDist(rng);

        if      (r < ILOSC_K)                           destStation = StationType::Kasa;
        else if (r < ILOSC_K + ILOSC_DKI)               destStation = StationType::DKI;
        else if (r < ILOSC_K + ILOSC_DKI + ILOSC_DKZ)   destStation = StationType::DKZ;
        else                                            destStation = StationType::EKH;

        seatsNeeded = isMinor ? 2 : 1;

        if (isMinor)
        {
            opiekun = new Opiekun;
        }

        if (isVip)
        {
            role = LogRole::VIP;
        }
    }

    ~Klient()
    {
        if (inBuilding || triedEnter)
        {
            Leave();
        }

        if (opiekun != nullptr)
        {
            delete opiekun;
        }
    }

    bool EnterBuilding()
    {
        // Sprawdzenie stanu banku
        if (!IsOpen())
        {
            return false;
        }

        // Czekanie w kolejce do banku
        if (!WaitInLine())
        {
            // Bank został zamknięty lub error
            return false;
        }

        // Wejście do banku
        return true;
    }

    bool GoToBiletomat()
    {
        int chosen_q = 0;
        {
            SemLockGuard lock(sems, SEM_SHM_MUTEX);

            if (!lock.IsLocked())
            {
                return false;
            }

            if (state.Data()->biletState[0] == (int)BiletomatState::OPEN &&
                state.Data()->biletState[1] == (int)BiletomatState::OPEN)
            {
                if (state.Data()->biletQueueLen[0] > state.Data()->biletQueueLen[1])
                {
                    chosen_q = 1;
                }
                else
                {
                    chosen_q = 0;
                }
            }
            else if (state.Data()->biletState[0] == (int)BiletomatState::OPEN)
            {
                chosen_q = 0;
            }
            else if (state.Data()->biletState[1] == (int)BiletomatState::OPEN)
            {
                chosen_q = 1;
            }
            else 
            {
                lock.Unlock();
                logger.Log(role, "Żaden biletomat nie jest czynny, wychodzę!");
                return false;
            }

            state.Data()->biletQueueLen[chosen_q]++;

            // Sprawdź czy nie wybudzić drugiego automatu

            if (state.Data()->biletQueueLen[chosen_q] > state.Data()->config.ticketThresholdK && 
                state.Data()->biletState[1 - chosen_q] == (int)BiletomatState::SLEEPING)
            {
                wakeBilet = true;
                state.Data()->biletState[1 - chosen_q] = (int)BiletomatState::OPEN;
            }
        }

        if (wakeBilet)
        {
            sems.Push((1 - chosen_q) == 0 ? SEM_BILETOMAT1_WAKE : SEM_BILETOMAT2_WAKE, 1);
        }

        TicketRequestMsg req{};
        req.mType = 1;
        req.clientPid = getpid();
        req.targetStation = (int)destStation;
        req.isVip = isVip;
        req.age = age;

        IPCStatus status = biletQueues[chosen_q]->Push(req, false, true);

        if (status != IPCStatus::OK)
        {
            {
                SemLockGuard lock(sems, SEM_SHM_MUTEX);

                if (!lock.IsLocked())
                {
                    return false;
                }

                state.Data()->biletQueueLen[chosen_q]--;
            }

            return false;
        }

        TicketReplyMsg reply{};

        status = biletReplyQueue.Pop(reply, getpid(), false, true);

        if (status != IPCStatus::OK || !reply.granted)
        {
            std::string denyString;
            denyString = "Bilet Odrzucony! Powód: ";
            switch(reply.rejectReason)
            {
                case 0: { denyString = "brak."; break; }
                case 1: 
                { 
                    denyString += "stanowisko: "; 
                    denyString += StationName((StationType)reply.assignedStation); 
                    denyString += " nie przyjmuje więcej klientów.";
                    break; 
                }
                case 2: 
                { 
                    denyString += "stanowisko: ";
                    denyString += StationName((StationType)reply.assignedStation);
                    denyString += " jest zamknięte.";
                    break; 
                }
                case 3: 
                { 
                    denyString += "zamykanie banku.";
                    break; 
                }
                case 4: 
                { 
                    denyString += "ewakuacja banku.";
                    break; 
                }
            }

            Log(denyString);

            {
                SemLockGuard lock(sems, SEM_SHM_MUTEX);

                if (!lock.IsLocked())
                {
                    return false;
                }

                state.Data()->totalClientsRejected++;
            }

            return false;
        }

        if (reply.granted)
        {
            std::string logReceived;
            logReceived += "Bilet: [";
            logReceived += std::to_string(reply.ticketNumber);
            logReceived += "] otrzymany! ";
            logReceived += "Idę do stanowiska ";
            logReceived += StationName((StationType)reply.assignedStation);
            Log(logReceived);

            ticketNumber = reply.ticketNumber;
        }

        return true;
    }

    void Log(std::string msg)
    {
        logger.Log(role, msg);
    }

private:
    bool IsOpen()
    {
        SemLockGuard lock(sems, SEM_SHM_MUTEX);

        if (!lock.IsLocked())
        {
            return false;
        }

        if (state.Data()->evacuation || state.Data()->closingTime || !state.Data()->bankOpen)
        {
            lock.Unlock();
            logger.Log(role, "Nie mogę wejść - bank zamknięty!");
            return false;
        }

        return true;
    }

    bool WaitInLine()
    {
        if (sems.Pop(SEM_BUILDING, seatsNeeded, true) != IPCStatus::OK)
        {
            return false;
        }

        triedEnter = true;

        if (!Enter())
        {
            return false;
        }

        inBuilding = true;

        return true;
    }

    bool Enter()
    {
        SemLockGuard lock(sems, SEM_SHM_MUTEX);

        if (!lock.IsLocked())
        {
            return false;
        }

        if (state.Data()->evacuation || state.Data()->closingTime || !state.Data()->bankOpen)
        {
            lock.Unlock();
            logger.Log(role, "Nie mogę wejść - bank zamknięty!");
            return false;
        }

        state.Data()->peopleInBuilding += seatsNeeded;

        return true;
    }

    void Leave()
    {
        if (inBuilding)
        {
            {
                SemLockGuard lock(sems, SEM_SHM_MUTEX);

                if (!lock.IsLocked())
                {
                    return;
                }

                state.Data()->peopleInBuilding -= seatsNeeded;
            }

            inBuilding = false;

            logger.Log(role, "Wyszedłem z banku.");

        }

        if (triedEnter)
        {
            sems.Push(SEM_BUILDING, seatsNeeded);
            triedEnter = false;
        }
    }



private:
    bool isMinor;
    int age;
    short seatsNeeded;
    bool isVip;
    StationType destStation;

    SharedMemory<BankState>& state;
    ErrorSender& sender;
    SemaphoreSet& sems;
    Logger& logger;
    MessageQueue* biletQueues[2];
    MessageQueue& biletReplyQueue;

    Opiekun* opiekun = nullptr;
    LogRole role = LogRole::KLIENT;

    bool triedEnter = false;
    bool inBuilding = false;
    bool wakeBilet = false;
    int ticketNumber = 0;

};