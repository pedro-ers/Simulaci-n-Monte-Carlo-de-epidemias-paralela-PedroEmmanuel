#pragma once

#include "ModeloSIR.h"

#include <cstddef>
#include <cstdint>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <system_error>

// ==========================================
// EXPORTACION DE LA GRILLA DIARIA A .NPY
// ==========================================
// Escribe un archivo compatible con NumPy (formato .npy version 1.0) con
// un frame uint8 por dia. La grilla se escribe de forma progresiva: cada
// frame se vuelca directamente desde la Cuadricula ya calculada, sin
// almacenar todos los frames en memoria.
//
// Mapeo de estados (garantizado por el enum Estado):
//   0 = Susceptible (S)
//   1 = Infectado    (I)
//   2 = Recuperado   (R)
//   3 = Fallecido    (D)
//
// Estructura del archivo .npy:
//   [6]   magia: 0x93 'N' 'U' 'M' 'P' 'Y'
//   [2]   version: 1, 0
//   [2]   longitud de la cabecera (uint16 little-endian)
//   [L]   cabecera ASCII con el diccionario de NumPy, rellenada con
//         espacios y terminada en '\n', de modo que
//         6 + 2 + 2 + L sea multiplo de 64
//   [N]   datos: frames * filas * columnas bytes en orden C (row-major)
//
// Diccionario de cabecera:
//   {'descr': '|u1', 'fortran_order': False,
//    'shape': (frames, filas, columnas), }

namespace ExportacionCuadriculas {

    // Obtiene la fecha y hora local en formato YYYYMMDD_HHMMSS.
    inline bool ObtenerMarcaTiempo(std::string& marca) {

        const std::time_t ahora = std::time(nullptr);
        std::tm tiempoLocal{};

#ifdef _WIN32
        if (localtime_s(&tiempoLocal, &ahora) != 0) {
            std::cerr << "Error: no se pudo obtener la fecha y hora local.\n";
            return false;
        }
#else
        if (localtime_r(&ahora, &tiempoLocal) == nullptr) {
            std::cerr << "Error: no se pudo obtener la fecha y hora local.\n";
            return false;
        }
#endif

        char marcaTiempo[32] = {};

        if (std::strftime(
                marcaTiempo,
                sizeof(marcaTiempo),
                "%Y%m%d_%H%M%S",
                &tiempoLocal) == 0) {

            std::cerr << "Error: no se pudo formatear la fecha y hora.\n";
            return false;
        }

        marca = marcaTiempo;
        return true;
    }

    // Crea la carpeta "resultados" y construye una ruta .npy unica con
    // fecha y hora. Si el nombre ya existe, anade un sufijo numerico.
    inline std::filesystem::path PrepararRutaNPY(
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

        std::string marcaTiempo;

        if (!ObtenerMarcaTiempo(marcaTiempo)) {
            return {};
        }

        std::string nombre = "cuadriculas_" + version;

        if (!sufijoHilos.empty()) {
            nombre += "_" + sufijoHilos;
        }

        nombre += "_" + marcaTiempo;

        std::filesystem::path ruta =
            carpetaResultados / (nombre + ".npy");

        std::error_code errorExiste;
        int intento = 1;

        while (std::filesystem::exists(ruta, errorExiste) &&
            !errorExiste) {

            ruta = carpetaResultados
                / (nombre + "_" + std::to_string(intento) + ".npy");
            intento++;
        }

        if (errorExiste) {
            std::cerr << "Error: no se pudo comprobar si el archivo "
                << "ya existe: " << errorExiste.message() << '\n';
            return {};
        }

        return ruta;
    }

    // Escribe la cabecera .npy version 1.0 para un array uint8 de forma
    // (frames, filas, columnas).
    inline bool EscribirCabeceraNPY(
        std::ofstream& archivo,
        std::uint64_t frames,
        std::uint64_t filas,
        std::uint64_t columnas
    ) {

        static_assert(
            sizeof(Estado) == 1,
            "Estado debe ocupar exactamente 1 byte"
        );

        static_assert(
            static_cast<std::uint8_t>(Estado::Susceptible) == 0,
            "Susceptible debe valer 0"
        );

        static_assert(
            static_cast<std::uint8_t>(Estado::Infectado) == 1,
            "Infectado debe valer 1"
        );

        static_assert(
            static_cast<std::uint8_t>(Estado::Recuperado) == 2,
            "Recuperado debe valer 2"
        );

        static_assert(
            static_cast<std::uint8_t>(Estado::Fallecido) == 3,
            "Fallecido debe valer 3"
        );

        // Diccionario de cabecera tal como lo escribe NumPy.
        const std::string diccionario =
            "{'descr': '|u1', 'fortran_order': False, 'shape': ("
            + std::to_string(frames) + ", "
            + std::to_string(filas) + ", "
            + std::to_string(columnas) + "), }";

        // Bloque completo: magia (6) + version (2) + longitud (2) + L.
        const std::size_t preambulo = 6 + 2 + 2;

        std::size_t longitudCabecera = diccionario.size() + 1; // + '\n'

        const std::size_t resto =
            (preambulo + longitudCabecera) % 64;

        if (resto != 0) {
            longitudCabecera += 64 - resto;
        }

        if (longitudCabecera > 65535) {
            std::cerr << "Error: la cabecera .npy excede el maximo "
                << "permitido por la version 1.0.\n";
            return false;
        }

        // Rellenar con espacios y terminar en '\n'.
        std::string cabecera = diccionario;
        cabecera.append(
            longitudCabecera - diccionario.size() - 1,
            ' '
        );
        cabecera.push_back('\n');

        const unsigned char magia[6] = {
            0x93, 'N', 'U', 'M', 'P', 'Y'
        };
        const unsigned char version[2] = { 1, 0 };

        archivo.write(
            reinterpret_cast<const char*>(magia),
            6
        );
        archivo.write(
            reinterpret_cast<const char*>(version),
            2
        );

        const std::uint16_t longitud16 =
            static_cast<std::uint16_t>(cabecera.size());

        const unsigned char bytesLongitud[2] = {
            static_cast<unsigned char>(longitud16 & 0xFFu),
            static_cast<unsigned char>((longitud16 >> 8) & 0xFFu)
        };

        archivo.write(
            reinterpret_cast<const char*>(bytesLongitud),
            2
        );
        archivo.write(
            cabecera.data(),
            static_cast<std::streamsize>(cabecera.size())
        );

        return static_cast<bool>(archivo);
    }

    // Abre el archivo, escribe la cabecera y calcula el tamano total
    // esperado (cabecera + frames * filas * columnas).
    inline bool AbrirArchivoNPY(
        std::ofstream& archivo,
        const std::filesystem::path& ruta,
        std::uint64_t frames,
        std::uint64_t filas,
        std::uint64_t columnas,
        std::uint64_t& tamanoEsperado
    ) {

        archivo.open(ruta, std::ios::binary | std::ios::trunc);

        if (!archivo.is_open()) {
            std::cerr << "Error: no se pudo abrir el archivo .npy: "
                << ruta.string() << '\n';
            return false;
        }

        if (!EscribirCabeceraNPY(archivo, frames, filas, columnas)) {
            std::cerr << "Error: fallo al escribir la cabecera .npy: "
                << ruta.string() << '\n';
            archivo.close();
            return false;
        }

        const std::streamoff tamanoCabecera =
            static_cast<std::streamoff>(archivo.tellp());

        tamanoEsperado =
            static_cast<std::uint64_t>(tamanoCabecera)
            + frames * filas * columnas;

        return true;
    }

    // Escribe un frame completo como bytes uint8 (1 byte por celda).
    inline bool EscribirFrameNPY(
        std::ofstream& archivo,
        const Cuadricula& cuadricula,
        std::size_t celdasEsperadas
    ) {

        if (cuadricula.size() != celdasEsperadas) {
            std::cerr << "Error: el frame no tiene el numero de celdas "
                << "esperado.\n";
            return false;
        }

        archivo.write(
            reinterpret_cast<const char*>(cuadricula.data()),
            static_cast<std::streamsize>(cuadricula.size())
        );

        return static_cast<bool>(archivo);
    }

    // Comprueba la escritura, cierra el archivo y verifica su tamano.
    inline bool CerrarArchivoNPY(
        std::ofstream& archivo,
        const std::filesystem::path& ruta,
        std::uint64_t tamanoEsperado
    ) {

        archivo.flush();

        if (!archivo) {
            std::cerr << "Error: fallo al escribir el archivo .npy: "
                << ruta.string() << '\n';
            archivo.close();
            return false;
        }

        archivo.close();

        if (archivo.fail()) {
            std::cerr << "Error: fallo al cerrar el archivo .npy: "
                << ruta.string() << '\n';
            return false;
        }

        std::error_code errorTamano;
        const std::uintmax_t tamanoReal =
            std::filesystem::file_size(ruta, errorTamano);

        if (errorTamano) {
            std::cerr << "Error: no se pudo comprobar el tamano del "
                << "archivo .npy: " << errorTamano.message() << '\n';
            return false;
        }

        if (tamanoReal != tamanoEsperado) {
            std::cerr << "Error: el archivo .npy tiene un tamano "
                << "inesperado (" << tamanoReal
                << " bytes; se esperaban "
                << tamanoEsperado << ").\n";
            return false;
        }

        return true;
    }
}
