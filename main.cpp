#include <iostream>
#include <string>
#include <vector>
#include <pthread.h>
#include <unistd.h>
#include <cstdlib>
#include <ctime>
using namespace std;

struct Parametros {
    long disco_mb;
    long bloque_kb;
    string mecanismo;
    long archivo_min_kb;
    long archivo_max_kb;
};

struct Archivo {
    int id;
    long tamano_kb;
    vector<int> bloques;
    vector<int> indices;
};

// peso pntero
const long TAM_PUNTERO = 4;
// compartido entre hilos
Parametros p;
vector<int> disco;
vector<Archivo> archivos;
pthread_mutex_t cerrojo = PTHREAD_MUTEX_INITIALIZER;
bool terminar = false;
int siguiente_id = 0;
int eliminados = 0;
long total_accesos = 0;
long cant_accesos = 0;

// pregunta los 5 datos
void leer_parametros(Parametros &p) {
    cout << "Tamaño del disco (MB): ";
    cin >> p.disco_mb;
    cout << "Tamaño de bloque (KB): ";
    cin >> p.bloque_kb;
    cout << "Mecanismo (contigua, enlazada o indexada): ";
    cin >> p.mecanismo;
    cout << "Tamaño minimo de archivo (KB): ";
    cin >> p.archivo_min_kb;
    cout << "Tamaño maximo de archivo (KB): ";
    cin >> p.archivo_max_kb;
}

// revisa q los datos tengan sentido
bool validar_parametros(Parametros &p){
    long disco_kb = p.disco_mb * 1024;

    if (p.disco_mb <= 0 || p.bloque_kb <= 0) {
        cout << "Error: disco y bloque deben ser mayores a 0" << endl;
        return false;
    }
    if (p.bloque_kb > disco_kb) {
        cout << "Error: el bloque no cabe en el disco" << endl;
        return false;
    }
    if (p.mecanismo != "contigua" && p.mecanismo != "enlazada" && p.mecanismo != "indexada") {
        cout << "Error: mecanismo invalido" << endl;
        return false;
    }
    if (p.archivo_min_kb <= 0 || p.archivo_max_kb < p.archivo_min_kb) {
        cout << "Error: rango de archivos invalido" << endl;
        return false;
    }
    if (p.archivo_max_kb > disco_kb) {
        cout << "Error: el archivo mas grande no cabe en el disco" << endl;
        return false;
    }

    return true;
}

// calcula cuantos bloques ocupa un archivo, redondeando pa arriba
long bloques_necesarios(long tamano_kb, long bloque_kb) {
    return (tamano_kb + bloque_kb - 1) / bloque_kb;
}

// crea un archivo con tamaño al azar
Archivo crear_archivo(Parametros &p, int id) {
    Archivo temp;
    temp.id = id;
    temp.tamano_kb = p.archivo_min_kb + rand() % (p.archivo_max_kb - p.archivo_min_kb + 1);
    return temp;
}

// busca el primer hueco de n bloques libres seguidos o -1 si no hay
long buscar_hueco(vector<int> &disco, long n) {
    long seguidos = 0;

    for (long i = 0; i < (long)disco.size(); i++) {
        if (disco[i] == -1) {
            seguidos++;
        } else {
            seguidos = 0;
        }
        if (seguidos == n) {
            return i - n + 1;
        }
    }

    return -1;
}

// mete el archivo en n bloques seguidos sino false
bool asignar_contigua(vector<int> &disco, Archivo &a, long n) {
    long inicio = buscar_hueco(disco, n);

    if (inicio == -1) {
        return false;
    }

    for (long i = inicio; i < inicio + n; i++) {
        disco[i] = a.id;
        a.bloques.push_back(i);
    }

    return true;
}

// bloques en enlazada, el puntero se come 4 bytes
long bloques_necesarios_enlazada(long tamano_kb, long bloque_kb) {
    long tamano_bytes = tamano_kb * 1024;
    long util_bytes = bloque_kb * 1024 - TAM_PUNTERO;

    return (tamano_bytes + util_bytes - 1) / util_bytes;
}

// agarra los primeros n bloques libre
bool asignar_enlazada(vector<int> &disco, Archivo &a, long n) {
    long libres = 0;

    for (auto b : disco) {
        if (b == -1) {
            libres++;
        }
    }
    if (libres < n) {
        return false;
    }

    for (long i = 0; i < (long)disco.size() && (long)a.bloques.size() < n; i++) {
        if (disco[i] == -1) {
            disco[i] = a.id;
            a.bloques.push_back(i);
        }
    }

    return true;
}

// bloques indice pa n datos
long bloques_indice_necesarios(long datos, long bloque_kb) {
    long cabe = bloque_kb * 1024 / TAM_PUNTERO;

    return (datos + cabe - 1) / cabe;
}

// primero los de indice, despues los de datos
bool asignar_indexada(vector<int> &disco, Archivo &a, long n_datos, long n_indices) {
    long libres = 0;
    long total = n_datos + n_indices;

    for (auto b : disco) {
        if (b == -1) {
            libres++;
        }
    }
    if (libres < total) {
        return false;
    }

    for (long i = 0; i < (long)disco.size() && (long)(a.indices.size() + a.bloques.size()) < total; i++) {
        if (disco[i] == -1) {
            disco[i] = a.id;
            if ((long)a.indices.size() < n_indices) {
                a.indices.push_back(i);
            } else {
                a.bloques.push_back(i);
            }
        }
    }

    return true;
}

// mira el mecanismo del usuario y asigna, false si no cupo
bool asignar(Parametros &p, vector<int> &disco, Archivo &a) {
    if (p.mecanismo == "contigua") {
        long n = bloques_necesarios(a.tamano_kb, p.bloque_kb);
        return asignar_contigua(disco, a, n);
    }
    if (p.mecanismo == "enlazada") {
        long n = bloques_necesarios_enlazada(a.tamano_kb, p.bloque_kb);
        return asignar_enlazada(disco, a, n);
    }

    long datos = bloques_necesarios(a.tamano_kb, p.bloque_kb);
    long indices = bloques_indice_necesarios(datos, p.bloque_kb);
    return asignar_indexada(disco, a, datos, indices);
}

// cuenta los bloques libres
long contar_libres() {
    long libres = 0;

    for (auto b : disco) {
        if (b == -1) {
            libres++;
        }
    }

    return libres;
}

// fragmentacion externa en %, lo libre q no esta en el hueco mas grande
long fragmentacion_externa() {
    long libres = 0;
    long seguidos = 0;
    long mayor_hueco = 0;

    for (auto b : disco) {
        if (b == -1) {
            libres++;
            seguidos++;
            if (seguidos > mayor_hueco) {
                mayor_hueco = seguidos;
            }
        } else {
            seguidos = 0;
        }
    }
    if (libres == 0) {
        return 0;
    }

    return 100 * (libres - mayor_hueco) / libres;
}

// sapear el disco
void mostrar_estado() {
    long libres = 0;
    long seguidos = 0;
    long mayor_hueco = 0;

    for (auto b : disco) {
        if (b == -1) {
            libres++;
            seguidos++;
            if (seguidos > mayor_hueco) {
                mayor_hueco = seguidos;
            }
        } else {
            seguidos = 0;
        }
    }

    cout << "---- estado del disco ----" << endl;
    cout << "Bloques totales: " << disco.size() << " (de " << p.bloque_kb << " KB)" << endl;
    cout << "Bloques ocupados: " << (long)disco.size() - libres << endl;
    cout << "Bloques libres: " << libres << ", el hueco libre mas grande es de " << mayor_hueco << endl;
    cout << "Archivos en el disco: " << archivos.size() << endl;

    for (const auto &a : archivos) {
        long usados = a.bloques.size() + a.indices.size();

        cout << "Archivo " << a.id << ": " << a.tamano_kb << " KB, usa " << usados
             << " bloques (" << usados * p.bloque_kb << " KB en disco), primer bloque "
             << a.bloques.front() << ", ultimo " << a.bloques.back();
        if (!a.indices.empty()) {
            cout << ", indice " << a.indices[0];
        }
        cout << endl;
    }
}

// espera n seg pero se corta si ya termino todo
void esperar(int seg) {
    for (int i = 0; i < seg && !terminar; i++) {
        sleep(1);
    }
}

// desde los 30 seg borra un archivo al azar cada 5 seg
void* hilo_eliminacion(void *) {
    esperar(30);

    while (!terminar) {
        pthread_mutex_lock(&cerrojo);

        if (!archivos.empty()) {
            int pos = rand() % archivos.size();
            Archivo a = archivos[pos];

            for (auto b : a.bloques) {
                disco[b] = -1;
            }
            for (auto b : a.indices) {
                disco[b] = -1;
            }

            archivos.erase(archivos.begin() + pos);
            eliminados++;
            cout << "Archivo " << a.id << " eliminado (" << a.tamano_kb << " KB) | libres: "
                 << contar_libres() << " de " << disco.size() << endl;
        }
        pthread_mutex_unlock(&cerrojo);

        esperar(5);
    }

    return NULL;
}

// desde los 30 seg accede a una posicion al azar de un archivo al azar y espera 5 seg
void* hilo_acceso(void *) {
    esperar(30);

    while (!terminar) {
        pthread_mutex_lock(&cerrojo);

        if (!archivos.empty()) {
            const Archivo &a = archivos[rand() % archivos.size()];
            long pos_kb = rand() % a.tamano_kb;
            long logico = pos_kb / p.bloque_kb;
            long accesos = 1;

            if (p.mecanismo == "enlazada") {
                long util_bytes = p.bloque_kb * 1024 - TAM_PUNTERO;

                logico = pos_kb * 1024 / util_bytes;
                accesos = logico + 1;
            }
            if (p.mecanismo == "indexada") {
                accesos = 2;
            }

            total_accesos += accesos;
            cant_accesos++;
            cout << "Acceso: archivo " << a.id << ", posicion " << pos_kb << " KB -> bloque logico "
                 << logico << ", bloque fisico " << a.bloques[logico] << ", accesos: " << accesos
                 << " | frag. externa: " << fragmentacion_externa() << "%" << endl;
        }
        pthread_mutex_unlock(&cerrojo);

        esperar(5);
    }

    return NULL;
}

// crea un archivo cada 2 seg
void* hilo_creacion(void *) {
    while (!terminar) {
        sleep(2);

        pthread_mutex_lock(&cerrojo);
        Archivo temp = crear_archivo(p, siguiente_id);

        if (asignar(p, disco, temp)) {
            archivos.push_back(temp);
            cout << "Archivo " << temp.id << " creado (" << temp.tamano_kb << " KB, usa "
                 << temp.bloques.size() + temp.indices.size() << " bloques) | libres: "
                 << contar_libres() << " de " << disco.size() << endl;
            siguiente_id++;
        } else {
            // contigua: si habia libres suficientes, fue fragmentacion
            if (p.mecanismo == "contigua" && contar_libres() >= bloques_necesarios(temp.tamano_kb, p.bloque_kb)) {
                cout << "No cupo el archivo " << temp.id << ": hay espacio pero fragmentado, fin" << endl;
            } else {
                cout << "No cupo el archivo " << temp.id << ": disco lleno, fin" << endl;
            }
            terminar = true;
        }
        pthread_mutex_unlock(&cerrojo);
    }

    return NULL;
}

int main() {

    int opcion = -1;
    bool ok = false;
    // pregunta hasta que ponga una opcion valida
    while (ok == false) {
        cout << "modo (0=manual, 1=contigua, 2=enlazada, 3=indexada): ";
        cin >> opcion;
        if(opcion >= 0 && opcion <= 3) {
            ok = true;
        } else {
            cout << "opcion invalida" << endl;
        }
    }

    if (opcion == 0) {
        leer_parametros(p);
    } else {
        // datos de prueba fijos, solo cambia el mecanismo
        p.disco_mb = 10;
        p.bloque_kb = 4;
        p.archivo_min_kb = 100;
        p.archivo_max_kb = 500;

        if (opcion == 1) {
            p.mecanismo = "contigua";
        }
        if (opcion == 2) {
            p.mecanismo = "enlazada";
        }
        if (opcion == 3) {
            p.mecanismo = "indexada";
        }
    }

    if (!validar_parametros(p)) {
        return 1;
    }

    cout << "Leido: " << p.disco_mb << " MB, bloque " << p.bloque_kb << " KB, "
        << p.mecanismo << ", archivos de " << p.archivo_min_kb << " a "
        << p.archivo_max_kb << " KB" << endl;

    long total_bloques = (p.disco_mb * 1024) / p.bloque_kb;
    disco.assign(total_bloques, -1);

    srand(time(NULL));

    pthread_t creador;
    pthread_t eliminador;
    pthread_t lector;

    pthread_create(&creador, NULL, hilo_creacion, NULL);
    pthread_create(&eliminador, NULL, hilo_eliminacion, NULL);
    pthread_create(&lector, NULL, hilo_acceso, NULL);

    pthread_join(creador, NULL);
    pthread_join(eliminador, NULL);
    pthread_join(lector, NULL);


    mostrar_estado();

    long libres = contar_libres();
    long total = disco.size();

    cout << "---- estadisticas ----" << endl;
    cout << "Utilizacion del disco: " << (total - libres) * 100 / total << "%" << endl;
    cout << "Archivos creados: " << siguiente_id << ", eliminados: " << eliminados << endl;
    cout << "Fragmentacion externa: " << fragmentacion_externa() << "%" << endl;
    if (cant_accesos > 0) {
        cout << "Promedio de accesos: " << (double)total_accesos / cant_accesos
             << " (" << cant_accesos << " accesos)" << endl;
    } else {
        cout << "No hubo accesos" << endl;
    }

    return 0;
}