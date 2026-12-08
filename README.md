# Simulación Monte-Carlo de Epidemias Paralela

Simulación epidemiológica basada en el modelo **SIRD**, implementada en **C++17**, con una versión secuencial y otra paralela mediante **OpenMP**. El proyecto representa una población de un millón de individuos y permite comparar la precisión y el rendimiento de ambas implementaciones.

## 1. Descripción general

La simulación representa una población distribuida en una cuadrícula bidimensional de 1000 × 1000 celdas. Cada celda representa un individuo que puede encontrarse en uno de cuatro estados: susceptible, infectado, recuperado o fallecido.

El proyecto incluye dos implementaciones:

- **Secuencial:** procesa la cuadrícula de manera ordenada y sirve como referencia de validación.
- **Paralela:** distribuye el procesamiento entre varios hilos mediante OpenMP.

Los objetivos principales son comprobar que ambas versiones produzcan resultados equivalentes y evaluar la aceleración obtenida mediante el procesamiento paralelo.

## 2. Modelo epidemiológico SIRD

Cada individuo puede encontrarse en uno de estos estados:

| Estado | Descripción |
|---|---|
| S — Susceptible | Puede contraer la enfermedad. |
| I — Infectado | Puede contagiar, recuperarse o fallecer. |
| R — Recuperado | Permanece recuperado y no vuelve a infectarse. |
| D — Fallecido | Permanece en estado terminal. |

### Parámetros de simulación

| Parámetro | Valor |
|---|---:|
| Población | 1.000.000 |
| Cuadrícula | 1000 × 1000 |
| Duración | 365 días |
| Infectados iniciales | 100 |
| Probabilidad de contagio (β) | 0,15 |
| Probabilidad de recuperación | 0,10 |
| Probabilidad de muerte | 0,01 |
| Semilla aleatoria | 42 |
| Vecindad | Moore (8 vecinos) |
| Tamaño de bloque | 100 × 100 |

La probabilidad de contagio depende del número de vecinos infectados:

\[
    P({contagio} | k)= 1 - ( 1 - beta)^k
\]
Donde:

-) (P({contagio} | k)\): representa la probabilidad de que un individuo susceptible se contagie, considerando que tiene (k) vecinos infectados.

-) (k): es la cantidad de vecinos infectados que rodean al individuo. En este proyecto se utiliza una vecindad de Moore, que considera hasta 8 vecinos.

-) (beta): es la probabilidad de contagio atribuida a cada vecino infectado. En la simulación se establece en 0.15 (15 %).

-) (1-\beta\): representa la probabilidad de no contagiarse por un vecino infectado.

-) ((1-\beta)^k): representa la probabilidad de no contagiarse por ninguno de los \(k\) vecinos infectados, suponiendo eventos independientes.

-) (1-(1-\beta)^k): calcula la probabilidad complementaria, es decir, la posibilidad de contagiarse por al menos uno de esos vecinos.

La cuadrícula utiliza fronteras abiertas: las posiciones fuera de sus límites no se consideran vecinos. Los parámetros son experimentales y no representan estimaciones epidemiológicas reales.

### Reproducibilidad

Se utiliza un generador pseudoaleatorio determinista basado en la semilla, el día, el índice de la celda y el tipo de evento. Esto permite obtener los mismos resultados en las versiones secuencial y paralela, independientemente del número de hilos.

**Nota:** el indicador `R0_aproximado` de los archivos CSV representa la razón entre nuevas infecciones e infectados activos del día anterior. No corresponde al número reproductivo básico epidemiológico clásico.

## 3. Implementación

### Versión secuencial

Recorre la cuadrícula y actualiza el estado de cada individuo utilizando las condiciones de sus ocho vecinos. Emplea doble buffer para evitar que las modificaciones del día actual afecten los cálculos de otras celdas.

### Versión paralela

Utiliza OpenMP para distribuir el procesamiento en bloques de 100 × 100 celdas. Incorpora:

- **División por bloques:** distribuye las regiones de la cuadrícula entre los hilos.
- **Celdas halo (*ghost cells*):** permiten consultar los vecinos ubicados en los límites de cada bloque.
- **Doble buffer:** mantiene la consistencia de las actualizaciones.
- **Reducciones paralelas:** consolidan las estadísticas de la población.

Se permiten ejecuciones con 1, 2, 4 y 8 hilos.

## 4. Validación de resultados

Se realizaron pruebas para comprobar la equivalencia entre ambas implementaciones.

En una prueba de 40.000 individuos (200 × 200), durante 30 días y con 40 infectados iniciales, ambas versiones obtuvieron los mismos resultados:

| Estado | Resultado final |
|---|---:|
| Susceptibles | 37.962 |
| Infectados | 690 |
| Recuperados | 1.221 |
| Fallecidos | 127 |

También se compararon las 366 cuadrículas de la simulación completa (un millón de individuos durante 365 días), obteniendo resultados idénticos entre las versiones secuencial y paralela.

## 5. Resultados de rendimiento

Se realizaron cinco ejecuciones por configuración, manteniendo constante el tamaño del problema y variando la cantidad de hilos.

| Configuración | Tiempo promedio (s) | Speedup |
|---|---:|---:|
| Secuencial | 3,4560 | 1,00× |
| Paralelo — 1 hilo | 2,1334 | 1,62× |
| Paralelo — 2 hilos | 1,4604 | 2,37× |
| Paralelo — 4 hilos | 0,9988 | 3,46× |
| Paralelo — 8 hilos | 0,8043 | 4,30× |

La configuración de ocho hilos obtuvo el menor tiempo promedio, con una aceleración de aproximadamente 4,30 veces respecto a la versión secuencial.

Los tiempos corresponden al procesamiento de la cuadrícula, el intercambio de búferes y el cálculo de estadísticas; no incluyen la exportación de archivos ni la impresión por consola.

## 6. Análisis y visualización

El directorio `Analisis_Python` contiene el notebook de análisis, las mediciones de rendimiento, las gráficas y la animación comparativa.

Los recursos principales son:

- `Analisis_Rendimiento_SIR.ipynb`: análisis de datos y generación de visualizaciones.
- `grafica_tiempos.png`: comparación de tiempos de ejecución.
- `grafica_speedup.png`: aceleración obtenida con diferentes cantidades de hilos.
- `comparacion_SIR_secuencial_vs_paralelo_mejorada.gif`: evolución animada de ambas simulaciones durante los 365 días.

Los archivos `.npy` contienen las cuadrículas de cada día y se utilizan para generar la animación. No se incluyen en GitHub debido a su tamaño.

## 7. Tecnologías y requisitos

| Tecnología | Uso |
|---|---|
| C++17 | Implementación de las simulaciones. |
| OpenMP | Procesamiento paralelo. |
| Visual Studio 2026 | Compilación y ejecución. |
| Python 3 | Análisis y visualización. |
| NumPy y Pandas | Procesamiento de datos. |
| Matplotlib y Pillow | Gráficas y animación. |
| Jupyter Notebook | Análisis experimental. |

Para instalar las dependencias de Python:

```bash
pip install numpy pandas matplotlib pillow jupyter
```

## 8. Instalación, configuración y ejecución

### 8.1. Requisitos

Para trabajar con el proyecto se recomienda utilizar **Visual Studio Code** como entorno de desarrollo integrado.

Herramientas necesarias:

- Visual Studio Code.
- Extensión C/C++ de Microsoft.
- Extensión Python de Microsoft.
- Extensión Jupyter de Microsoft.
- Visual Studio 2026 o sus Build Tools, con el compilador MSVC y MSBuild.
- Python 3.13 o compatible.
- Bibliotecas Python: NumPy, Matplotlib, Pillow e IPykernel.

### 8.2. Abrir el proyecto

1. Clonar el repositorio.
2. Abrir la carpeta raíz del proyecto en Visual Studio Code.
3. Seleccionar el intérprete de Python correspondiente a la instalación local.
4. Comprobar que el compilador MSVC está disponible desde Developer Command Prompt for Visual Studio.

### 8.3. Compilar los proyectos C++

Abrir Developer Command Prompt for Visual Studio 2026 y situarse en la carpeta raíz del proyecto.

Compilar la solución completa mediante:

```cmd
msbuild SimulacionEpidemias.slnx /p:Configuration=Release /p:Platform=x64
```

La solución contiene dos implementaciones:

- `SIR_Secuencial`: versión secuencial del modelo epidemiológico.
- `SIR_Paralelo`: versión paralela mediante OpenMP.

### 8.4. Ejecutar las simulaciones

Después de compilar, ejecutar el programa correspondiente desde Visual Studio Code o desde la terminal, utilizando los ejecutables generados.

La versión paralela permite configurar la cantidad de hilos de ejecución mediante argumentos:

- 1 hilo.
- 2 hilos.
- 4 hilos.
- 8 hilos.

Si no se especifica una cantidad, se utiliza la configuración predeterminada del programa.

Las simulaciones generan archivos CSV con las estadísticas epidemiológicas y archivos NPY con las cuadrículas de evolución de la población.

### 8.5. Análisis de resultados con Python

Abrir el archivo:

`Analisis_Python/Analisis_Rendimiento_SIR.ipynb`

Visual Studio Code permite ejecutar el notebook mediante la extensión Jupyter.

El análisis utiliza NumPy, Matplotlib y Pillow para procesar los resultados, generar gráficas de rendimiento y producir visualizaciones de la evolución epidemiológica.

Antes de ejecutar el análisis, comprobar que los archivos CSV y NPY requeridos se encuentran en las rutas configuradas en el notebook.

### 8.6. Resultados

Los resultados generados se organizan en las carpetas correspondientes a cada implementación y en `Analisis_Python`, donde se almacenan las gráficas, animaciones y archivos de análisis.

## 9. Estructura del repositorio

```text
Simulación Monte-Carlo/
├── Analisis_Python/
├── SIR_Paralelo/
├── SIR_Secuencial/
├── .gitignore
├── README.md
└── SimulacionEpidemias.slnx
```

Los archivos de compilación y las cuadrículas `.npy` se excluyen del repositorio para evitar incluir archivos temporales y datos de gran tamaño.

## 10. Limitaciones

- La población se representa mediante una cuadrícula con vecindad de Moore.
- No se modelan migraciones, nacimientos ni reinfecciones.
- Las probabilidades son constantes y no están calibradas con datos reales.
- Las pruebas de rendimiento corresponden a un entorno de hardware específico.
- La simulación utiliza una semilla fija para garantizar la reproducibilidad.

## 11. Autor y matrícula

**Pedro Emmanuel Rosario Sánchez**
**2025-1079**

**Repositorio:** [GitHub — Simulación Monte-Carlo de epidemias paralela](https://github.com/pedro-ers/Simulaci-n-Monte-Carlo-de-epidemias-paralela-PedroEmmanuel)