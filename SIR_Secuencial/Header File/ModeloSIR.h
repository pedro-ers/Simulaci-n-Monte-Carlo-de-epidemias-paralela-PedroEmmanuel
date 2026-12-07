#pragma once

#include "Configuracion.h"

#include <cstdint>
#include <cstddef>
#include <vector>
#include <cmath>
#include <algorithm>

// Estados posibles de cada persona.
enum class Estado : std::uint8_t {
    Susceptible,
    Infectado,
    Recuperado,
    Fallecido
};

using Cuadricula = std::vector<Estado>;

// ==========================================
// GENERADOR ALEATORIO DETERMINISTA
// ==========================================
// Depende solo de la semilla, el dia, el indice global de la celda y el
// evento. No usa estado compartido, por lo que es seguro en paralelo y
// produce exactamente la misma secuencia en ambas versiones.

inline std::uint64_t MezclarNumero(std::uint64_t valor) {

    valor += 0x9e3779b97f4a7c15ULL;
    valor = (valor ^ (valor >> 30)) * 0xbf58476d1ce4e5b9ULL;
    valor = (valor ^ (valor >> 27)) * 0x94d049bb133111ebULL;

    return valor ^ (valor >> 31);
}

inline double NumeroAleatorioDeterminista(
    unsigned int semilla,
    int dia,
    std::size_t indice,
    unsigned int evento
) {

    std::uint64_t clave = semilla;

    clave ^= static_cast<std::uint64_t>(dia)
        * 0x9e3779b97f4a7c15ULL;

    clave ^= static_cast<std::uint64_t>(indice)
        * 0xbf58476d1ce4e5b9ULL;

    clave ^= static_cast<std::uint64_t>(evento)
        * 0x94d049bb133111ebULL;

    const std::uint64_t valor = MezclarNumero(clave);

    return static_cast<double>(valor >> 11)
        * (1.0 / 9007199254740992.0);
}

// ==========================================
// CONTAR VECINOS INFECTADOS (VECINDAD DE MOORE)
// ==========================================

inline int ContarVecinosInfectados(
    const Cuadricula& cuadricula,
    int fila,
    int columna
) {

    int contador = 0;

    for (int desplazamientoFila = -1;
        desplazamientoFila <= 1;
        desplazamientoFila++) {

        for (int desplazamientoColumna = -1;
            desplazamientoColumna <= 1;
            desplazamientoColumna++) {

            if (desplazamientoFila == 0 &&
                desplazamientoColumna == 0) {
                continue;
            }

            const int nuevaFila = fila + desplazamientoFila;
            const int nuevaColumna = columna + desplazamientoColumna;

            if (nuevaFila < 0 ||
                nuevaFila >= Configuracion::FILAS ||
                nuevaColumna < 0 ||
                nuevaColumna >= Configuracion::COLUMNAS) {
                continue;
            }

            const std::size_t indice =
                static_cast<std::size_t>(nuevaFila)
                * Configuracion::COLUMNAS
                + nuevaColumna;

            if (cuadricula[indice] == Estado::Infectado) {
                contador++;
            }
        }
    }

    return contador;
}

// ==========================================
// CALCULAR NUEVO ESTADO A PARTIR DE LOS VECINOS
// ==========================================
// Esta funcion contiene las reglas epidemiologicas y se comparte de forma
// identica (mismo codigo) en las versiones secuencial y paralela.

inline Estado CalcularNuevoEstadoDesdeVecinos(
    Estado estadoActual,
    int vecinosInfectados,
    int dia,
    std::size_t indiceGlobal
) {

    if (estadoActual == Estado::Recuperado ||
        estadoActual == Estado::Fallecido) {
        return estadoActual;
    }

    if (estadoActual == Estado::Susceptible) {

        if (vecinosInfectados == 0) {
            return Estado::Susceptible;
        }

        // P(contagio) = 1 - (1 - beta)^k
        const double probabilidadInfeccion =
            1.0 - std::pow(
                1.0 - Configuracion::PROBABILIDAD_CONTAGIO,
                vecinosInfectados
            );

        const double aleatorio = NumeroAleatorioDeterminista(
            Configuracion::SEMILLA,
            dia,
            indiceGlobal,
            1
        );

        if (aleatorio < probabilidadInfeccion) {
            return Estado::Infectado;
        }

        return Estado::Susceptible;
    }

    if (estadoActual == Estado::Infectado) {

        const double aleatorioMuerte = NumeroAleatorioDeterminista(
            Configuracion::SEMILLA,
            dia,
            indiceGlobal,
            2
        );

        if (aleatorioMuerte < Configuracion::PROBABILIDAD_MUERTE) {
            return Estado::Fallecido;
        }

        const double aleatorioRecuperacion = NumeroAleatorioDeterminista(
            Configuracion::SEMILLA,
            dia,
            indiceGlobal,
            3
        );

        if (aleatorioRecuperacion <
            Configuracion::PROBABILIDAD_RECUPERACION) {
            return Estado::Recuperado;
        }

        return Estado::Infectado;
    }

    return estadoActual;
}

// ==========================================
// CALCULAR NUEVO ESTADO DE UNA CELDA
// ==========================================

inline Estado CalcularNuevoEstado(
    const Cuadricula& cuadricula,
    int fila,
    int columna,
    int dia
) {

    const std::size_t indice =
        static_cast<std::size_t>(fila)
        * Configuracion::COLUMNAS
        + columna;

    const int vecinosInfectados =
        ContarVecinosInfectados(cuadricula, fila, columna);

    return CalcularNuevoEstadoDesdeVecinos(
        cuadricula[indice],
        vecinosInfectados,
        dia,
        indice
    );
}

// ==========================================
// INICIALIZAR POBLACION
// ==========================================

inline void InicializarPoblacion(Cuadricula& cuadricula) {

    const std::size_t totalPersonas =
        static_cast<std::size_t>(Configuracion::FILAS)
        * Configuracion::COLUMNAS;

    cuadricula.assign(totalPersonas, Estado::Susceptible);

    // Colocar los infectados iniciales en el centro.
    const int lado = static_cast<int>(
        std::sqrt(Configuracion::INFECTADOS_INICIALES)
        );

    const int inicioFila = (Configuracion::FILAS - lado) / 2;
    const int inicioColumna = (Configuracion::COLUMNAS - lado) / 2;

    int colocados = 0;

    for (int fila = inicioFila;
        fila < Configuracion::FILAS &&
        colocados < Configuracion::INFECTADOS_INICIALES;
        fila++) {

        for (int columna = inicioColumna;
            columna < Configuracion::COLUMNAS &&
            colocados < Configuracion::INFECTADOS_INICIALES;
            columna++) {

            const std::size_t indice =
                static_cast<std::size_t>(fila)
                * Configuracion::COLUMNAS
                + columna;

            cuadricula[indice] = Estado::Infectado;
            colocados++;
        }
    }
}

// ==========================================
// ACTUALIZAR CUADRICULA - VERSION SECUENCIAL
// ==========================================
// Recorre la cuadricula completa y escribe en el buffer siguiente. La
// lectura se hace siempre desde "actual", por lo que ninguna persona
// cambia de estado mas de una vez en el mismo dia.

inline void ActualizarCuadricula(
    const Cuadricula& actual,
    Cuadricula& siguiente,
    int dia
) {

    for (int fila = 0; fila < Configuracion::FILAS; fila++) {

        for (int columna = 0;
            columna < Configuracion::COLUMNAS;
            columna++) {

            const std::size_t indice =
                static_cast<std::size_t>(fila)
                * Configuracion::COLUMNAS
                + columna;

            siguiente[indice] =
                CalcularNuevoEstado(actual, fila, columna, dia);
        }
    }
}
