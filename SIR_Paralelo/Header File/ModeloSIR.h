#pragma once

#include "Configuracion.h"

#include <cstdint>
#include <cstddef>
#include <vector>
#include <cmath>
#include <algorithm>

#include <omp.h>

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
// produce exactamente la misma secuencia que la version secuencial.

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
// CALCULAR NUEVO ESTADO A PARTIR DE LOS VECINOS
// ==========================================
// Esta funcion contiene las reglas epidemiologicas y se mantiene identica
// (mismo codigo) en las versiones secuencial y paralela.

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
// INICIALIZAR POBLACION
// ==========================================
// Misma logica que SIR_Secuencial: coloca INFECTADOS_INICIALES en el
// centro de la cuadricula.

inline void InicializarPoblacion(Cuadricula& cuadricula) {

    const std::size_t totalPersonas =
        static_cast<std::size_t>(Configuracion::FILAS)
        * Configuracion::COLUMNAS;

    cuadricula.assign(totalPersonas, Estado::Susceptible);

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
// ACTUALIZACION PARALELA CON BLOQUES Y HALOS
// ==========================================
// La cuadricula se divide en bloques de TAMANO_BLOQUE x TAMANO_BLOQUE.
// Cada bloque se copia a un buffer local con una celda fantasma (halo)
// alrededor. Las celdas interiores del bloque consultan sus 8 vecinos
// dentro de ese buffer local, incluyendo las celdas fantasma.
//
// Cada hilo escribe solo en las celdas interiores de su bloque. Esas
// celdas son disjuntas entre bloques, por lo que no hay condiciones de
// carrera. La lectura se hace siempre desde "actual" y la escritura en
// "siguiente" (doble bufer).

inline void ActualizarCuadriculaParalela(
    const Cuadricula& actual,
    Cuadricula& siguiente,
    int dia,
    int numHilos
) {

    const int tamanoBloque = Configuracion::TAMANO_BLOQUE;

    const int bloquesFilas =
        (Configuracion::FILAS + tamanoBloque - 1) / tamanoBloque;

    const int bloquesColumnas =
        (Configuracion::COLUMNAS + tamanoBloque - 1) / tamanoBloque;

    const int totalBloques = bloquesFilas * bloquesColumnas;

#pragma omp parallel for num_threads(numHilos) schedule(static)
    for (int numeroBloque = 0;
        numeroBloque < totalBloques;
        numeroBloque++) {

        const int bloqueFila = numeroBloque / bloquesColumnas;
        const int bloqueColumna = numeroBloque % bloquesColumnas;

        const int inicioFila = bloqueFila * tamanoBloque;
        const int inicioColumna = bloqueColumna * tamanoBloque;

        const int alto = std::min(
            tamanoBloque,
            Configuracion::FILAS - inicioFila
        );

        const int ancho = std::min(
            tamanoBloque,
            Configuracion::COLUMNAS - inicioColumna
        );

        // Buffer local: celdas interiores + una celda de halo alrededor.
        const int altoConHalo = alto + 2;
        const int anchoConHalo = ancho + 2;

        Cuadricula bloqueConHalo(
            static_cast<std::size_t>(altoConHalo) * anchoConHalo,
            Estado::Susceptible
        );

        // Copiar el bloque y sus celdas fantasma desde la cuadricula actual.
        for (int filaLocal = 0;
            filaLocal < altoConHalo;
            filaLocal++) {

            for (int columnaLocal = 0;
                columnaLocal < anchoConHalo;
                columnaLocal++) {

                const int filaGlobal = inicioFila + filaLocal - 1;
                const int columnaGlobal = inicioColumna + columnaLocal - 1;

                // Fuera de la cuadricula global: el halo queda como
                // Susceptible y no se cuenta como vecino infectado.
                if (filaGlobal < 0 ||
                    filaGlobal >= Configuracion::FILAS ||
                    columnaGlobal < 0 ||
                    columnaGlobal >= Configuracion::COLUMNAS) {
                    continue;
                }

                const std::size_t indiceGlobal =
                    static_cast<std::size_t>(filaGlobal)
                    * Configuracion::COLUMNAS
                    + columnaGlobal;

                const std::size_t indiceLocal =
                    static_cast<std::size_t>(filaLocal)
                    * anchoConHalo
                    + columnaLocal;

                bloqueConHalo[indiceLocal] = actual[indiceGlobal];
            }
        }

        // Calcular exclusivamente las celdas interiores del bloque.
        for (int filaLocal = 1;
            filaLocal <= alto;
            filaLocal++) {

            for (int columnaLocal = 1;
                columnaLocal <= ancho;
                columnaLocal++) {

                int vecinosInfectados = 0;

                // Consultar los 8 vecinos de Moore usando el halo local.
                for (int df = -1; df <= 1; df++) {

                    for (int dc = -1; dc <= 1; dc++) {

                        if (df == 0 && dc == 0) {
                            continue;
                        }

                        const std::size_t indiceVecino =
                            static_cast<std::size_t>(filaLocal + df)
                            * anchoConHalo
                            + (columnaLocal + dc);

                        if (bloqueConHalo[indiceVecino] ==
                            Estado::Infectado) {
                            vecinosInfectados++;
                        }
                    }
                }

                const int filaGlobal = inicioFila + filaLocal - 1;
                const int columnaGlobal = inicioColumna + columnaLocal - 1;

                const std::size_t indiceGlobal =
                    static_cast<std::size_t>(filaGlobal)
                    * Configuracion::COLUMNAS
                    + columnaGlobal;

                const std::size_t indiceLocal =
                    static_cast<std::size_t>(filaLocal)
                    * anchoConHalo
                    + columnaLocal;

                siguiente[indiceGlobal] =
                    CalcularNuevoEstadoDesdeVecinos(
                        bloqueConHalo[indiceLocal],
                        vecinosInfectados,
                        dia,
                        indiceGlobal
                    );
            }
        }
    }
}
