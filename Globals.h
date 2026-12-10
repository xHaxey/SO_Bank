#pragma once
#include <vector>
#include <string>

#define NUM_K 2     // liczba kasjerów
#define NUM_DKB 1   // liczba DKB
#define NUM_DKI 1   // liczba DKI
#define NUM_DKZ 1   // liczba DKZ
#define NUM_EKH 1   // liczba EKH
#define NUM_B 2     // liczba biletomatów

#define L1 10 // liczba osób przyjęta przez DKB w jednym dniu
#define L2 12 // liczba osób przyjęta przez DKZ w jednym dniu
#define L3 20 // liczba osób przyjęta przez EKH w jednym dniu

#define ILOSC_K 0.60   // procent osób idących do kasjerów w jednym dniu
#define ILOSC_DKI 0.20 // procent osób idących do DKI w jednym dniu 
#define ILOSC_DKZ 0.10 // procent osób idących do DKZ w jednym dniu
#define ILOSC_EKH 0.10 // procent osób idących do EKH w jednym dniu
#define ILOSC_DKB 0.0  // procent osób idących do DKB w jednym dniu

struct Proc
{
    int num;
    std::string path;
    std::string name;
};

Proc kasjer = 
{
    NUM_K,
    "./Kasjer",
    "Kasjer"
};

Proc dkb =
{
    NUM_DKB,
    "./DKB",
    "DKB"
};

Proc dki =
{
    NUM_DKI,
    "./DKI",
    "DKI"
};

Proc dkz = 
{
    NUM_DKZ,
    "./DKZ",
    "DKZ"
};

Proc ekh =
{
    NUM_EKH,
    "./EKH",
    "EKH"
};

Proc biletomat =
{
    NUM_B,
    "./Biletomat",
    "Biletomat"
};

static std::vector<Proc*> processes =
{
    &kasjer,
    &dkb,
    &dki,
    &dkz,
    &ekh,
    &biletomat

};