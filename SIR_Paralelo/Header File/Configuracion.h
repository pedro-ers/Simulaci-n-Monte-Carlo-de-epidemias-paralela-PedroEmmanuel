#pragma once

namespace Configuracion {

    constexpr int FILAS = 1000;
    constexpr int COLUMNAS = 1000;
    constexpr int DIAS_SIMULACION = 365;

    constexpr int INFECTADOS_INICIALES = 100;

    constexpr double PROBABILIDAD_CONTAGIO = 0.15;
    constexpr double PROBABILIDAD_RECUPERACION = 0.10;
    constexpr double PROBABILIDAD_MUERTE = 0.01;

    constexpr unsigned int SEMILLA = 42;

    constexpr int NUM_VECINOS = 8;

    // Tamano de cada bloque de trabajo (solo lo usa la version paralela).
    constexpr int TAMANO_BLOQUE = 100;
}
