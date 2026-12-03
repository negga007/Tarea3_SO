# Tarea 3 - Simulación de asignación de archivos en disco

Sistemas Operativos, UDP, ignacio espinoza

## Compilar y ejecutar

    g++ -Wall -Wextra -std=c++17 -o tarea3 main.cpp -lpthread
    ./tarea3
## Modos y parámetros

Al iniciar pide un modo:

- 0: ingreso manual. Pide tamaño del disco (MB), tamaño de bloque (KB), mecanismo (contigua, enlazada o indexada) y tamaño mínimo y máximo de los archivos (KB).
- 1, 2 o 3: modos de prueba con datos fijos (disco de 10 MB, bloque de 4 KB, archivos de 100 a 500 KB) y el mecanismo contigua, enlazada o indexada respectivamente. usado para pruebas

En el modo manual se valida que disco y bloque sean mayores a 0, que el bloque quepa en el disco, que el mecanismo sea uno de los tres, que el rango de archivos sea válido y que el archivo más grande quepa en el disco.

## Cómo funciona

- El disco es un vector de bloques: -1 es libre y cualquier otro valor es el id del archivo dueño.
- Cada archivo tiene una ficha con su id, tamaño, bloques de datos y bloques índice, así siempre se sabe qué bloques usa y dónde están.
- Un hilo crea un archivo de tamaño aleatorio (dentro del rango) cada 2 segundos.
- Desde los 30 segundos, un hilo elimina un archivo al azar cada 5 segundos y libera sus bloques, y otro hilo accede a una posición al azar de un archivo al azar cada 5 segundos. El acceso muestra el bloque lógico, el bloque físico, los accesos necesarios y la fragmentación externa.
- Un mutex protege el disco y la tabla de archivos entre los hilos.
- La simulación termina cuando no cabe un archivo nuevo: porque el disco está lleno o, en contigua, porque hay bloques libres pero ningún hueco seguido suficiente.
- Al final muestra el estado del disco y las estadísticas: utilización, archivos creados y eliminados, fragmentación externa y promedio de accesos.

## Funciones implementadas

- `leer_parametros` y `validar_parametros`: leen por entrada estándar los parámetros del programa y verifican que los tamaños, el rango de archivos y el mecanismo sean válidos.
- `crear_archivo`: crea un archivo con un tamaño aleatorio dentro del rango definido.
- `bloques_necesarios`, `bloques_necesarios_enlazada` y `bloques_indice_necesarios`: calculan cuántos bloques de datos e índice requiere un archivo según el mecanismo, descontando el espacio de los punteros (4 bytes).
- `buscar_hueco` y `asignar_contigua`: buscan el primer hueco de bloques contiguos suficiente (primer ajuste) y lo asignan al archivo.
- `asignar_enlazada`: asigna los primeros bloques libres del disco para la asignación enlazada.
- `asignar_indexada`: asigna primero los bloques índice y luego los bloques de datos en los primeros bloques libres disponibles.
- `asignar`: llama a la función de asignación que corresponde según el mecanismo elegido.
- `contar_libres` y `fragmentacion_externa`: cuentan los bloques disponibles y calculan el porcentaje de fragmentación externa del disco.
- `mostrar_estado`: muestra el resumen del disco y los bloques ocupados por cada archivo activo.
- `esperar`: espera la cantidad de segundos indicada revisando cada segundo si la simulación terminó para cortar los hilos a tiempo.
- `hilo_creacion`, `hilo_eliminacion` y `hilo_acceso`: hilos encargados de crear archivos cada 2 segundos y, desde los 30 segundos, eliminar un archivo al azar y simular accesos cada 5 segundos protegiendo los datos con un mutex.
- `main`: gestiona la selección de modo, inicializa el disco, ejecuta y espera a los hilos, y muestra las estadísticas finales.

## Decisiones de diseño

- El enunciado no dice la unidad de los tamaños de archivo, se ingresan en KB.
- El total de bloques del disco es la división entera (un bloque incompleto no existe). Los bloques de un archivo se redondean hacia arriba.
- Contigua: primer ajuste, el primer hueco de bloques seguidos que alcance.
- Enlazada: cada bloque guarda un puntero de 4 bytes (el enunciado no dice el tamaño), así que guarda 4 bytes menos de datos y un archivo puede usar un bloque más que en contigua. Toma los primeros bloques libres, estén juntos o no.
- Indexada: los punteros van en bloques índice aparte. Cada bloque índice guarda (tamaño del bloque en bytes / 4) punteros; con bloque de 4 KB son 1024 punteros, suficientes para archivos de hasta 4 MB. Si un archivo necesita más, usa varios bloques índice.
- Posición de acceso: un desplazamiento en KB dentro del archivo.
- Costo de acceso: contigua 1; enlazada bloque lógico + 1 (se recorre la cadena desde el primer bloque); indexada 2 (bloque índice y bloque de datos), suponiendo que la tabla de archivos conoce los bloques índice de cada archivo.
- Fragmentación externa = (bloques libres - hueco libre más grande) / bloques libres x 100. Se calcula igual en los tres mecanismos, pero solo en contigua impide asignar un archivo.
- Utilización = bloques ocupados / bloques totales x 100.

## Limitación conocida
- Los campos numéricos se leen como enteros. Si se escribe un decimal (por ejemplo 4.5), se lee la parte entera y el resto (.5) se lee en el campo siguiente. Casi siempre la validación lo rechaza y el programa termina con un mensaje de error, pero si el decimal va en el último campo (tamaño máximo de archivo) o en el modo, se acepta y se trunca (500.5 queda en 500).
- El mecanismo distingue mayúsculas: hay que escribirlo en minúsculas (contigua, enlazada o indexada).
## Video
https://www.youtube.com/watch?v=aDaZ3lVpbXk
https://drive.google.com/file/d/14gU1WtXuQP0KTffP_NC84H3PwN3GjgVp/view?usp=sharing
