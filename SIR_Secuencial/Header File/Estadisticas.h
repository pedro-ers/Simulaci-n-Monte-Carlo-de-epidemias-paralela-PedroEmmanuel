#pragma once

#include "ModeloSIR.h"

#include <vector>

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
// ESTADISTICAS - RECORRIDO SECUENCIAL
// ==========================================
// Solo cuenta estados. Las metricas derivadas (infectados acumulados,
// nuevos infectados e indicador R0 aproximado) se calculan en el main con
// la misma logica que en la version paralela.

inline Estadisticas CalcularEstadisticas(
    const Cuadricula& cuadricula,
    int dia
) {

    Estadisticas resultado;
    resultado.dia = dia;

    for (const Estado estado : cuadricula) {

        switch (estado) {

        case Estado::Susceptible:
            resultado.susceptibles++;
            break;

        case Estado::Infectado:
            resultado.infectados++;
            break;

        case Estado::Recuperado:
            resultado.recuperados++;
            break;

        case Estado::Fallecido:
            resultado.fallecidos++;
            break;
        }
    }

    return resultado;
}
