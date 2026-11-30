#include <iostream>
#include <string>

using namespace std;

struct Parametros {
    long disco_mb;
    long bloque_kb;
    string mecanismo;
    long archivo_min_kb;
    long archivo_max_kb;
};

// pedidura de los  5 datos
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

// revisa q los datos tengan sentido, devuelve false si algo esta malo
bool validar_parametros(Parametros &p) {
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

int main() {
    Parametros p;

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

    return 0;
}