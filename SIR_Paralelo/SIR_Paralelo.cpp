#include <iostream>
#include <fstream>
#include <iomanip>
#include <chrono>
#include <string>
#include <utility>
#include <cstdlib>
#include <cstddef>
#include <filesystem>
#include <ctime>
#include <cstdint>
#include <system_error>

#include <omp.h>

#include "Header File/Configuracion.h"
#include "Header File/ModeloSIR.h"
#include "Header File/Estadisticas.h"
#include "Header File/ExportarCuadricula.h"

namespace {

    // Prepara la carpeta "resultados" y construye una ruta de CSV unica
    // con fecha y hora (YYYYMMDD_HHMMSS). No sobrescribe archivos previos:
    // si el nombre ya existe, anade un sufijo numerico.
    std::filesystem::path PrepararRutaCSV(
        const std::string& version,
        const std::string& sufijoHilos
    ) {

        const std::filesystem::path carpetaResultados = "resultados";

        std::error_code errorCarpeta;
        std::filesystem::create_directories(
            carpetaResultados,
            errorCarpeta
        );

        if (errorCarpeta) {
            std::cerr << "Error: no se pudo crear la carpeta '"
                << carpetaResultados.string() << "': "
                << errorCarpeta.message() << '\n';
            return {};
        }

        const std::time_t ahora = std::time(nullptr);
        std::tm tiempoLocal{};

#ifdef _WIN32
        if (localtime_s(&tiempoLocal, &ahora) != 0) {
            std::cerr << "Error: no se pudo obtener la fecha y hora local.\n";
            return {};
        }
#else
        if (localtime_r(&ahora, &tiempoLocal) == nullptr) {
            std::cerr << "Error: no se pudo obtener la fecha y hora local.\n";
            return {};
        }
#endif

        char marcaTiempo[32] = {};
        const std::size_t longitudMarca = std::strftime(
            marcaTiempo,
            sizeof(marcaTiempo),
            "%Y%m%d_%H%M%S",
            &tiempoLocal
        );

        if (longitudMarca == 0) {
            std::cerr << "Error: no se pudo formatear la fecha y hora.\n";
            return {};
        }

        std::string nombre = "resultados_" + version;

        if (!sufijoHilos.empty()) {
            nombre += "_" + sufijoHilos;
        }

        nombre += "_" + std::string(marcaTiempo);

        std::filesystem::path ruta =
            carpetaResultados / (nombre + ".csv");

        std::error_code errorExiste;
        int intento = 1;

        while (std::filesystem::exists(ruta, errorExiste) &&
            !errorExiste) {

            ruta = carpetaResultados
                / (nombre + "_" + std::to_string(intento) + ".csv");
            intento++;
        }

        if (errorExiste) {
            std::cerr << "Error: no se pudo comprobar si el archivo "
                << "ya existe: " << errorExiste.message() << '\n';
            return {};
        }

        return ruta;
    }

    // Escribe todas las columnas y filas del historial. Comprueba la
    // apertura, la escritura y el cierre del archivo.
    bool GuardarHistorialCSV(
        const std::filesystem::path& ruta,
        const HistorialEstadisticas& historial
    ) {

        if (ruta.empty()) {
            return false;
        }

        std::ofstream archivo(ruta);

        if (!archivo.is_open()) {
            std::cerr << "Error: no se pudo abrir el archivo CSV: "
                << ruta.string() << '\n';
            return false;
        }

        archivo << "Dia,Susceptibles,Infectados,Recuperados,"
            << "Fallecidos,InfectadosAcumulados,"
            << "NuevosInfectados,R0_aproximado\n";

        archivo << std::fixed << std::setprecision(6);

        for (const Estadisticas& dato : historial) {

            archivo << dato.dia << ','
                << dato.susceptibles << ','
                << dato.infectados << ','
                << dato.recuperados << ','
                << dato.fallecidos << ','
                << dato.infectadosAcumulados << ','
                << dato.nuevosInfectados << ','
                << dato.R0 << '\n';
        }

        archivo.flush();

        if (!archivo) {
            std::cerr << "Error: fallo al escribir el archivo CSV: "
                << ruta.string() << '\n';
            return false;
        }

        archivo.close();

        if (archivo.fail()) {
            std::cerr << "Error: fallo al cerrar el archivo CSV: "
                << ruta.string() << '\n';
            return false;
        }

        std::error_code errorAbsoluta;
        const std::filesystem::path rutaAbsoluta =
            std::filesystem::absolute(ruta, errorAbsoluta);

        std::cout << "\nCSV generado: "
            << (errorAbsoluta ? ruta.string() : rutaAbsoluta.string())
            << '\n';

        return true;
    }
}

int main(int argc, char* argv[]) {

    using Reloj = std::chrono::steady_clock;

    // ==========================================
    // CONFIGURACION DE HILOS
    // ==========================================

    int numHilos = 4;

    if (argc > 1) {
        numHilos = std::atoi(argv[1]);
    }

    if (numHilos != 1 &&
        numHilos != 2 &&
        numHilos != 4 &&
        numHilos != 8) {

        std::cout << "Cantidad de hilos no valida.\n";
        std::cout << "Valores permitidos: 1, 2, 4 u 8.\n";
        return 1;
    }

    omp_set_dynamic(0);

    // ==========================================
    // DATOS INICIALES
    // ==========================================

    const std::size_t totalPersonas =
        static_cast<std::size_t>(Configuracion::FILAS)
        * Configuracion::COLUMNAS;

    Cuadricula cuadriculaActual;
    Cuadricula cuadriculaSiguiente(
        totalPersonas,
        Estado::Susceptible
    );

    InicializarPoblacion(cuadriculaActual);

    HistorialEstadisticas historial;
    historial.reserve(
        static_cast<std::size_t>(Configuracion::DIAS_SIMULACION) + 1
    );

    // ==========================================
    // INFORMACION DE LA SIMULACION
    // ==========================================

    std::cout << "========================================\n";
    std::cout << " SIMULACION SIR - VERSION PARALELA\n";
    std::cout << "========================================\n";
    std::cout << "Poblacion: " << totalPersonas << '\n';
    std::cout << "Dias: " << Configuracion::DIAS_SIMULACION << '\n';
    std::cout << "Hilos utilizados: " << numHilos << '\n';
    std::cout << "Tamano de bloque: "
        << Configuracion::TAMANO_BLOQUE
        << " x "
        << Configuracion::TAMANO_BLOQUE
        << '\n';
    std::cout << "OpenMP disponible: "
        << omp_get_max_threads()
        << " hilos maximos del entorno\n";
    std::cout << "----------------------------------------\n";

    // ==========================================
    // ESTADO INICIAL
    // ==========================================

    Estadisticas inicial =
        CalcularEstadisticasParalelas(cuadriculaActual, 0, numHilos);

    inicial.infectadosAcumulados =
        static_cast<int>(totalPersonas) - inicial.susceptibles;
    inicial.nuevosInfectados = 0;
    inicial.R0 = 0.0;

    historial.push_back(inicial);

    std::cout << "Dia 0: "
        << inicial.infectados
        << " infectados iniciales.\n\n";

    // ==========================================
    // EXPORTACION DE CUADRICULAS DIARIAS (.npy)
    // ==========================================
    // El archivo se abre antes del ciclo y se escribe un frame por dia.
    // La escritura se realiza fuera del intervalo cronometrado (despues
    // de finDia y de tiempoSimulacion += ...).

    const std::filesystem::path rutaCuadriculas =
        ExportacionCuadriculas::PrepararRutaNPY(
            "paralelo",
            std::to_string(numHilos) + "_hilos"
        );

    std::ofstream archivoCuadriculas;
    std::uint64_t tamanoEsperadoCuadriculas = 0;
    bool archivoCuadriculasAbierto = false;
    bool exportacionCuadriculasActiva = false;

    if (!rutaCuadriculas.empty()) {

        archivoCuadriculasAbierto =
            ExportacionCuadriculas::AbrirArchivoNPY(
                archivoCuadriculas,
                rutaCuadriculas,
                static_cast<std::uint64_t>(
                    Configuracion::DIAS_SIMULACION) + 1,
                static_cast<std::uint64_t>(Configuracion::FILAS),
                static_cast<std::uint64_t>(Configuracion::COLUMNAS),
                tamanoEsperadoCuadriculas
            );

        if (archivoCuadriculasAbierto) {

            exportacionCuadriculasActiva =
                ExportacionCuadriculas::EscribirFrameNPY(
                    archivoCuadriculas,
                    cuadriculaActual,
                    totalPersonas
                );

            if (!exportacionCuadriculasActiva) {
                std::cerr << "Error: fallo al escribir el frame 0 "
                    << "en " << rutaCuadriculas.string() << '\n';
            }
        }
    }

    // ==========================================
    // CICLO PRINCIPAL DE SIMULACION
    // ==========================================
    // El cronometro mide solo actualizacion + estadisticas de cada dia.
    // La impresion por consola y el CSV quedan fuera de la medicion.

    std::chrono::duration<double> tiempoSimulacion{ 0.0 };

    for (int dia = 1;
        dia <= Configuracion::DIAS_SIMULACION;
        dia++) {

        const auto inicioDia = Reloj::now();

        ActualizarCuadriculaParalela(
            cuadriculaActual,
            cuadriculaSiguiente,
            dia,
            numHilos
        );

        std::swap(cuadriculaActual, cuadriculaSiguiente);

        Estadisticas resultado =
            CalcularEstadisticasParalelas(
                cuadriculaActual,
                dia,
                numHilos
            );

        const auto finDia = Reloj::now();

        tiempoSimulacion += finDia - inicioDia;

        // Metricas derivadas, identicas en ambas versiones.
        resultado.infectadosAcumulados =
            static_cast<int>(totalPersonas) - resultado.susceptibles;

        resultado.nuevosInfectados =
            resultado.infectadosAcumulados
            - historial.back().infectadosAcumulados;

        if (historial.back().infectados > 0) {
            resultado.R0 =
                static_cast<double>(resultado.nuevosInfectados)
                / historial.back().infectados;
        }
        else {
            resultado.R0 = 0.0;
        }

        historial.push_back(resultado);

        // Frame del dia, fuera del intervalo cronometrado.
        if (exportacionCuadriculasActiva) {

            if (!ExportacionCuadriculas::EscribirFrameNPY(
                    archivoCuadriculas,
                    cuadriculaActual,
                    totalPersonas)) {

                std::cerr << "Error: fallo al escribir el frame del dia "
                    << dia << " en "
                    << rutaCuadriculas.string() << '\n';

                exportacionCuadriculasActiva = false;
            }
        }

        // Mostrar avances cada 30 dias y al finalizar.
        if (dia % 30 == 0 ||
            dia == Configuracion::DIAS_SIMULACION) {

            std::cout << "Dia " << std::setw(3) << dia
                << " | S: " << resultado.susceptibles
                << " | I: " << resultado.infectados
                << " | R: " << resultado.recuperados
                << " | D: " << resultado.fallecidos
                << '\n';
        }
    }

    // Cierre del archivo .npy (fuera del cronometro).
    if (archivoCuadriculasAbierto) {

        const bool cierreCorrecto =
            ExportacionCuadriculas::CerrarArchivoNPY(
                archivoCuadriculas,
                rutaCuadriculas,
                tamanoEsperadoCuadriculas
            );

        if (cierreCorrecto && exportacionCuadriculasActiva) {

            std::error_code errorAbsoluta;
            const std::filesystem::path rutaAbsoluta =
                std::filesystem::absolute(
                    rutaCuadriculas,
                    errorAbsoluta
                );

            std::cout << "\nCuadriculas NPY generadas: "
                << (errorAbsoluta
                    ? rutaCuadriculas.string()
                    : rutaAbsoluta.string())
                << '\n';
        }
    }

    // ==========================================
    // GUARDAR RESULTADOS EN CSV
    // ==========================================

    const std::filesystem::path rutaCSV =
        PrepararRutaCSV(
            "paralelo",
            std::to_string(numHilos) + "_hilos"
        );

    if (!rutaCSV.empty()) {
        GuardarHistorialCSV(rutaCSV, historial);
    }

    // ==========================================
    // RESULTADOS FINALES
    // ==========================================

    const Estadisticas& final = historial.back();

    std::cout << "\n========================================\n";
    std::cout << " RESULTADOS FINALES\n";
    std::cout << "========================================\n";

    std::cout << "Dias simulados: " << final.dia << '\n';
    std::cout << "Susceptibles: " << final.susceptibles << '\n';
    std::cout << "Infectados: " << final.infectados << '\n';
    std::cout << "Recuperados: " << final.recuperados << '\n';
    std::cout << "Fallecidos: " << final.fallecidos << '\n';
    std::cout << "Infectados acumulados: "
        << final.infectadosAcumulados << '\n';

    std::cout << "Tiempo de simulacion: "
        << std::fixed << std::setprecision(5)
        << tiempoSimulacion.count()
        << " segundos\n";

    std::cout << "Hilos utilizados: " << numHilos << '\n';
    std::cout << "========================================\n";

    return 0;
}
