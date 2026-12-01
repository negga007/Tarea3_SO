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

// crea un archivo cada 2 seg
void* hilo_creacion(void *) {
    while (!terminar) {
        sleep(2);

        pthread_mutex_lock(&cerrojo);
        Archivo temp = crear_archivo(p, siguiente_id);

        if (asignar(p, disco, temp)) {
            archivos.push_back(temp);
            cout << "Archivo " << temp.id << " creado (" << temp.tamano_kb << " KB)" << endl;
            siguiente_id++;
        } else {
            cout << "No cupo el archivo " << temp.id << ", fin" << endl;
            terminar = true;
        }
        pthread_mutex_unlock(&cerrojo);
    }

    return NULL;
}

int main() {

    bool flojera = false;
    cout << "estas con flojera? (1=si, 0=no): ";
    cin >> flojera;

    // datos de pruea fijos ya que de a uno de lata
    if (flojera) {
        p.disco_mb = 10;
        p.bloque_kb = 4;
        p.mecanismo = "contigua";
        p.archivo_min_kb = 100;
        p.archivo_max_kb = 500;
    } else {
        leer_parametros(p);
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
    pthread_create(&creador, NULL, hilo_creacion, NULL);
    pthread_join(creador, NULL);

    // cuentar libres
    long libres = 0;
    for (auto b : disco) {
        if (b == -1) {
            libres++;
        }
    }

    cout << "Bloques totales: " << total_bloques << ", libres: " << libres << endl;

    for (const auto &a : archivos) {
        cout << "Archivo " << a.id << ": " << a.tamano_kb << " KB";
        if (!a.indices.empty()) {
            cout << ", indice:";
            for (auto b : a.indices) {
                cout << " " << b;
            }
        }
        cout << ", bloques:";
        for (auto b : a.bloques) {
            cout << " " << b;
        }
        cout << endl;
    }



    return 0;
}