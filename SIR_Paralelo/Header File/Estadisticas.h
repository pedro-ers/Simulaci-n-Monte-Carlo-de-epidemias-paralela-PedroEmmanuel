#pragma once

#include "ModeloSIR.h"

#include <vector>
#include <omp.h>

struct Estadisticas {

    int dia = 0;

    int susceptibles = 0;
    int infectados = 0;
    int recuperados = 0;
    int fallecidos = 0;

    int infectadosAcumulados = 0;
    int nuevosInfectados = 0;

    // Indicador aproximado de reproduccion diaria:
    // nuevos contagios del dia / infectados activos del dia anterior.
    // No debe confundirse con el R0 epidemiologico clasico. Se conserva el
    // nombre de campo "R0" por compatibilidad con los CSV existentes.
    double R0 = 0.0;
};

using HistorialEstadisticas = std::vector<Estadisticas>;

// ==========================================
// ESTADISTICAS - REDUCCION PARALELA
// ==========================================
// Solo cuenta estados. Las metricas derivadas (infectados acumulados,
// nuevos infectados e indicador R0 aproximado) se calculan en el main con
// la misma logica que en la version secuencial.

inline Estadisticas CalcularEstadisticasParalelas(
    const Cuadricula& cuadricula,
    int dia,
    int numHilos
) {

    long long susceptibles = 0;
    long long infectados = 0;
    long long recuperados = 0;
    long long fallecidos = 0;

    const int totalCeldas = static_cast<int>(cuadricula.size());

#pragma omp parallel for num_threads(numHilos) reduction(+:susceptibles,infectados,recuperados,fallecidos) schedule(static)
    for (int indice = 0; indice < totalCeldas; indice++) {

        switch (cuadricula[indice]) {

        case Estado::Susceptible:
            susceptibles++;
            break;

        case Estado::Infectado:
            infectados++;
            break;

        case Estado::Recuperado:
            recuperados++;
            break;

        case Estado::Fallecido:
            fallecidos++;
            break;
        }
    }

    Estadisticas resultado;

    resultado.dia = dia;
    resultado.susceptibles = static_cast<int>(susceptibles);
    resultado.infectados = static_cast<int>(infectados);
    resultado.recuperados = static_cast<int>(recuperados);
    resultado.fallecidos = static_cast<int>(fallecidos);

    return resultado;
}
