// ============================================================================
//  WattControl - EA3: una semana real con funciones, sobrecarga y matrices
//  Autor: Alfredo Gonzalez
//  Negocio: Panaderia (precios de la semana SUPUESTOS, ver PDF)
//
//  Compilar (VS Code + MSYS2):  g++ wattcontrol.cpp -o wattcontrol.exe
//  Ejecutar:                     ./wattcontrol.exe
//
//  Relaciones entre clases (las 5 de la Evidencia 2):
//   1. Herencia      : CargaCritica y CargaAplazable heredan de Carga
//   2. Polimorfismo  : Negocio llama decidir() y usoSinGestor() por Carga*
//   3. Composicion   : Negocio TIENE un Medidor (nace y muere con el Negocio)
//   4. Agregacion    : Negocio usa Carga* creadas en el main (viven fuera)
//   5. Asociacion    : Negocio conoce al Mercado para pedirle precios
// ============================================================================
#include <iostream>
#include <iomanip>
#include <string>
#include <cctype>
using namespace std;

// ------------------------------- configuracion ------------------------------
#define DIAS 7
#define HORAS 24
#define MAX_CARGAS 10
const int SEMANAS_MES = 4;
const string NOMBRES_DIAS[DIAS] = {"Lunes", "Martes", "Miercoles", "Jueves",
                                   "Viernes", "Sabado", "Domingo"};

// ============================================================================
//  Funciones libres: SOBRECARGA de costo()  (mismo nombre, parametros distintos)
// ============================================================================
// 1) Costo de UNA hora: potencia (kW) x precio ($/kWh)
float costo(float kW, float precio) {
    return kW * precio;
}
// 2) Suma del costo de VARIAS horas guardadas en un arreglo (por ejemplo un dia)
float costo(const float costos[], int n) {
    float total = 0;
    for (int i = 0; i < n; i++) total += costos[i];
    return total;
}
// 3) Suma del costo de una SEMANA completa guardada en una matriz [dias][24]
float costo(const float costos[][HORAS], int dias) {
    float total = 0;
    for (int d = 0; d < dias; d++) total += costo(costos[d], HORAS); // reusa la 2)
    return total;
}

// ============================================================================
//  Funciones libres de string: validar textos con empty(), length() y at()
// ============================================================================
// Devuelve true si el texto es valido; si no, deja en "error" el motivo.
bool esNombreValido(const string& texto, string& error) {
    if (texto.empty()) {
        error = "No puede estar vacio.";
        return false;
    }
    if (texto.length() < 3) {
        error = "Debe tener minimo 3 letras.";
        return false;
    }
    if (!isupper(static_cast<unsigned char>(texto.at(0)))) {
        error = "La primera letra debe ser mayuscula.";
        return false;
    }
    for (size_t i = 0; i < texto.length(); i++) {
        char c = texto.at(i);
        if (!isalpha(static_cast<unsigned char>(c)) && c != ' ') {
            error = "Solo se permiten letras y espacios.";
            return false;
        }
    }
    return true;
}

// Pide un nombre y lo vuelve a pedir hasta que cumpla las reglas.
string pedirNombre(const string& etiqueta) {
    string texto, error;
    while (true) {
        cout << etiqueta << ": ";
        getline(cin, texto);
        if (esNombreValido(texto, error)) return texto;
        cout << "  [X] " << error << " Intente de nuevo.\n";
    }
}

// Lee un entero de forma segura (si escriben letras, no se rompe el programa).
int leerEntero(const string& mensaje) {
    string linea;
    while (true) {
        cout << mensaje;
        getline(cin, linea);
        if (linea.empty()) continue;
        bool ok = true;
        for (size_t i = 0; i < linea.length(); i++)
            if (!isdigit(static_cast<unsigned char>(linea.at(i)))) ok = false;
        if (ok) return stoi(linea);
        cout << "  [X] Escriba solo un numero.\n";
    }
}

// ============================================================================
//  Clase base abstracta Carga
// ============================================================================
class Carga {
protected:
    string nombre;
    float potenciaKW;
public:
    Carga(string n, float kW) : nombre(n), potenciaKW(kW) {}
    virtual ~Carga() {}

    // Regla del gestor: con el precio de esta hora decide si se enciende.
    virtual bool decidir(float precio, int hora, float umbral) = 0;
    // Como se usaria la carga SIN gestor (costumbre del negocio).
    virtual bool usoSinGestor(int hora) const = 0;
    virtual void reiniciarDia() {}
    virtual bool esAplazable() const { return false; }
    virtual string tipo() const = 0;

    string getNombre() const { return nombre; }
    float getPotencia() const { return potenciaKW; }
};

// ----------------------------------------------------------------------------
//  CargaCritica: no se puede mover, funciona siempre en su horario.
// ----------------------------------------------------------------------------
class CargaCritica : public Carga {
private:
    int horaInicio;   // incluida
    int horaFin;      // excluida
public:
    CargaCritica(string n, float kW, int ini, int fin)
        : Carga(n, kW), horaInicio(ini), horaFin(fin) {}

    bool enHorario(int hora) const { return hora >= horaInicio && hora < horaFin; }

    bool decidir(float /*precio*/, int hora, float /*umbral*/) override {
        return enHorario(hora);            // no importa el precio
    }
    bool usoSinGestor(int hora) const override { return enHorario(hora); }
    string tipo() const override { return "Critica"; }
};

// ----------------------------------------------------------------------------
//  CargaAplazable: debe cumplir unas horas minimas al dia, pero el gestor
//  elige las horas baratas. Sin gestor se usa a la hora de costumbre.
// ----------------------------------------------------------------------------
class CargaAplazable : public Carga {
private:
    int horasMinimas;
    int horaHabitual;     // hora en que el dueno la prende sin gestor
    int horasHoy;         // horas que lleva encendida hoy
public:
    CargaAplazable(string n, float kW, int minimas, int habitual)
        : Carga(n, kW), horasMinimas(minimas), horaHabitual(habitual), horasHoy(0) {}

    bool decidir(float precio, int hora, float umbral) override {
        if (horasHoy >= horasMinimas) return false;        // ya cumplio
        int faltan = horasMinimas - horasHoy;
        int quedan = HORAS - hora;                          // horas que quedan del dia
        if (precio <= umbral || quedan <= faltan) {         // barato, o ya no hay espera
            horasHoy++;
            return true;
        }
        return false;
    }
    bool usoSinGestor(int hora) const override {
        return hora >= horaHabitual && hora < horaHabitual + horasMinimas;
    }
    void reiniciarDia() override { horasHoy = 0; }
    bool esAplazable() const override { return true; }
    bool cumplioMinimo() const { return horasHoy >= horasMinimas; }
    int getHorasMinimas() const { return horasMinimas; }
    string tipo() const override { return "Aplazable"; }
};

// ============================================================================
//  Medidor: acumula energia y dinero (parte del Negocio - composicion)
// ============================================================================
class Medidor {
private:
    float kWhTotal;
    float costoTotal;
public:
    Medidor() : kWhTotal(0), costoTotal(0) {}
    void registrar(float kW, float precio) {
        kWhTotal += kW;                     // 1 hora encendida = kW x 1 h
        costoTotal += costo(kW, precio);    // usa la sobrecarga 1)
    }
    void reiniciar() { kWhTotal = 0; costoTotal = 0; }
    float getKWh() const { return kWhTotal; }
    float getCosto() const { return costoTotal; }
};

// ============================================================================
//  Mercado: guarda la semana de precios en la matriz PRECIOS[7][24]
//  Precios SUPUESTOS en $/kWh (mas caros de 6:00 a 9:00 pm).
// ============================================================================
class Mercado {
private:
    static const float PRECIOS[DIAS][HORAS];   // fila = dia, columna = hora
public:
    // Precio de un dia y una hora (reemplaza al rand() de la Evidencia 2)
    float precio(int dia, int hora) const {
        if (dia < 0 || dia >= DIAS || hora < 0 || hora >= HORAS) return 0;
        return PRECIOS[dia][hora];
    }
    // Promedio del precio de un dia: el gestor lo usa como umbral
    float promedio(int dia) const {
        float suma = 0;
        for (int h = 0; h < HORAS; h++) suma += PRECIOS[dia][h];
        return suma / HORAS;
    }
    // Hora con el precio mas alto de la semana (devuelve dia y hora por referencia)
    float precioMaximo(int& diaMax, int& horaMax) const {
        diaMax = 0; horaMax = 0;
        for (int d = 0; d < DIAS; d++)
            for (int h = 0; h < HORAS; h++)
                if (PRECIOS[d][h] > PRECIOS[diaMax][horaMax]) { diaMax = d; horaMax = h; }
        return PRECIOS[diaMax][horaMax];
    }
    void mostrarPrecios() const {
        cout << "\n  PRECIOS DE LA SEMANA ($/kWh) - fila = dia, columna = hora\n";
        cout << "  " << setw(10) << left << "Hora" << right;
        for (int h = 0; h < HORAS; h++) cout << setw(5) << h;
        cout << "\n";
        for (int d = 0; d < DIAS; d++) {
            cout << "  " << setw(10) << left << NOMBRES_DIAS[d] << right;
            for (int h = 0; h < HORAS; h++) cout << setw(5) << (int)PRECIOS[d][h];
            cout << "\n";
        }
        int dM, hM;
        float pM = precioMaximo(dM, hM);
        cout << "  Precio mas alto: $" << (int)pM << "/kWh el " << NOMBRES_DIAS[dM]
             << " a las " << hM << ":00\n";
    }
};

// Los 168 precios supuestos de la semana. Hora:  0 ... 23
const float Mercado::PRECIOS[DIAS][HORAS] = {
    {425, 422, 408, 415, 421, 447, 564, 640, 686, 703, 689, 665, 652, 638, 655, 671, 717, 824, 1080, 1146, 1123, 879, 635, 502}, // Lunes
    {442, 439, 425, 421, 438, 464, 570, 657, 703, 720, 706, 682, 669, 655, 661, 688, 734, 830, 1107, 1173, 1150, 896, 652, 519}, // Martes
    {469, 455, 452, 448, 465, 491, 597, 684, 730, 736, 733, 709, 685, 682, 688, 715, 761, 857, 1184, 1250, 1216, 923, 679, 535}, // Miercoles
    {456, 442, 439, 435, 441, 478, 584, 660, 717, 723, 720, 696, 672, 669, 675, 691, 748, 844, 1120, 1197, 1163, 910, 666, 522}, // Jueves
    {463, 449, 435, 442, 448, 485, 591, 667, 724, 730, 716, 703, 679, 665, 682, 698, 755, 851, 1142, 1219, 1185, 906, 673, 529}, // Viernes
    {415, 401, 387, 394, 400, 426, 543, 619, 665, 682, 668, 655, 631, 617, 634, 650, 696, 803, 1029, 1095, 1072, 858, 625, 481}, // Sabado
    {366, 363, 349, 345, 362, 388, 505, 581, 627, 644, 630, 606, 593, 579, 585, 612, 658, 765,  941, 1007,  984, 820, 576, 443}  // Domingo
};

// ============================================================================
//  Negocio: TIENE un Medidor, USA cargas y CONOCE al Mercado
// ============================================================================
class Negocio {
private:
    string nombre;
    string responsable;
    Medidor medidor;                  // composicion
    Carga* cargas[MAX_CARGAS];        // agregacion
    int numCargas;
    Mercado* mercado;                 // asociacion
    float costos[DIAS][HORAS];        // costo de cada hora CON gestor
    float costosSinGestor[DIAS][HORAS];
    int diasCumplidos[MAX_CARGAS];    // dias que cada aplazable cumplio sus horas
    bool simulado;

    // ---- funciones propias con parametros y valor de retorno ----
    float costoDia(int dia) const { return costo(costos[dia], HORAS); }       // sobrecarga 2)
    float costoDiaSinGestor(int dia) const { return costo(costosSinGestor[dia], HORAS); }

    int diaMasCaro() const {
        int mayor = 0;
        for (int d = 1; d < DIAS; d++)
            if (costoDia(d) > costoDia(mayor)) mayor = d;
        return mayor;
    }
    // Hora mas cara de la semana segun la matriz costos; devuelve el costo
    float horaMasCara(int& dia, int& hora) const {
        dia = 0; hora = 0;
        for (int d = 0; d < DIAS; d++)
            for (int h = 0; h < HORAS; h++)
                if (costos[d][h] > costos[dia][hora]) { dia = d; hora = h; }
        return costos[dia][hora];
    }
    float ahorroSemanal() const {
        return costo(costosSinGestor, DIAS) - costo(costos, DIAS);           // sobrecarga 3)
    }
    float porcentajeAhorro() const {
        float sin = costo(costosSinGestor, DIAS);
        return sin > 0 ? ahorroSemanal() * 100 / sin : 0;
    }

public:
    Negocio(string n, string r, Mercado* m)
        : nombre(n), responsable(r), numCargas(0), mercado(m), simulado(false) {
        for (int i = 0; i < MAX_CARGAS; i++) diasCumplidos[i] = 0;
    }

    bool agregarCarga(Carga* c) {
        if (numCargas >= MAX_CARGAS) return false;
        cargas[numCargas++] = c;
        return true;
    }

    void mostrarCargas() const {
        cout << "\n  CARGAS DE " << nombre << "\n";
        cout << "  " << left << setw(26) << "Nombre" << setw(11) << "Tipo"
             << right << setw(8) << "kW" << "\n";
        for (int i = 0; i < numCargas; i++)
            cout << "  " << left << setw(26) << cargas[i]->getNombre()
                 << setw(11) << cargas[i]->tipo() << right << setw(8)
                 << fixed << setprecision(1) << cargas[i]->getPotencia() << "\n";
    }

    // Recorre la matriz de precios con dos for anidados (7 dias x 24 horas)
    void simularSemana() {
        medidor.reiniciar();
        for (int i = 0; i < numCargas; i++) diasCumplidos[i] = 0;

        for (int d = 0; d < DIAS; d++) {
            for (int i = 0; i < numCargas; i++) cargas[i]->reiniciarDia();
            float umbral = mercado->promedio(d);

            for (int h = 0; h < HORAS; h++) {
                float p = mercado->precio(d, h);
                costos[d][h] = 0;
                costosSinGestor[d][h] = 0;
                for (int i = 0; i < numCargas; i++) {
                    // Polimorfismo: cada carga decide segun su propia regla
                    if (cargas[i]->decidir(p, h, umbral)) {
                        costos[d][h] += costo(cargas[i]->getPotencia(), p);
                        medidor.registrar(cargas[i]->getPotencia(), p);
                    }
                    if (cargas[i]->usoSinGestor(h))
                        costosSinGestor[d][h] += costo(cargas[i]->getPotencia(), p);
                }
            }
            // Al cerrar el dia se revisa si cada aplazable cumplio sus horas
            for (int i = 0; i < numCargas; i++) {
                CargaAplazable* a = dynamic_cast<CargaAplazable*>(cargas[i]);
                if (a != nullptr && a->cumplioMinimo()) diasCumplidos[i]++;
            }
        }
        simulado = true;
        cout << "\n  Semana simulada: " << DIAS * HORAS << " horas recorridas.\n";
        cout << "  Energia consumida con gestor: " << fixed << setprecision(1)
             << medidor.getKWh() << " kWh\n";
    }

    void mostrarReporte() const {
        if (!simulado) {
            cout << "\n  Primero use la opcion 'Simular la semana real'.\n";
            return;
        }
        cout << fixed << setprecision(0);
        cout << "\n  ============================================================\n";
        cout << "   REPORTE SEMANAL - " << nombre << "\n";
        cout << "   Responsable: " << responsable << "\n";
        cout << "  ============================================================\n";
        cout << "  " << left << setw(12) << "Dia" << right << setw(14) << "Con gestor"
             << setw(14) << "Sin gestor" << setw(12) << "Ahorro" << "\n";
        cout << "  ------------------------------------------------------------\n";
        for (int d = 0; d < DIAS; d++) {
            float con = costoDia(d), sin = costoDiaSinGestor(d);
            cout << "  " << left << setw(12) << NOMBRES_DIAS[d] << right
                 << setw(4) << "$" << setw(10) << con
                 << setw(4) << "$" << setw(10) << sin
                 << setw(4) << "$" << setw(8) << (sin - con) << "\n";
        }
        cout << "  ------------------------------------------------------------\n";
        float totalCon = costo(costos, DIAS);
        float totalSin = costo(costosSinGestor, DIAS);
        cout << "  " << left << setw(12) << "TOTAL" << right
             << setw(4) << "$" << setw(10) << totalCon
             << setw(4) << "$" << setw(10) << totalSin
             << setw(4) << "$" << setw(8) << ahorroSemanal() << "\n\n";

        int dCaro = diaMasCaro();
        cout << "  Dia mas caro        : " << NOMBRES_DIAS[dCaro]
             << " ($" << costoDia(dCaro) << ")\n";
        int dH, hH;
        float cH = horaMasCara(dH, hH);
        cout << "  Hora mas cara       : " << NOMBRES_DIAS[dH] << " a las " << hH
             << ":00 ($" << cH << " en esa hora, precio $"
             << mercado->precio(dH, hH) << "/kWh)\n";
        cout << "  Costo sin gestor    : $" << totalSin << "\n";
        cout << "  Costo con gestor    : $" << totalCon << "\n";
        cout << "  Ahorro semanal      : $" << ahorroSemanal()
             << " (" << setprecision(1) << porcentajeAhorro() << "%)\n" << setprecision(0);
        cout << "  Ahorro mensual (x" << SEMANAS_MES << ") : $"
             << ahorroSemanal() * SEMANAS_MES << "\n";

        cout << "\n  Cumplimiento de horas minimas (cargas aplazables):\n";
        for (int i = 0; i < numCargas; i++) {
            CargaAplazable* a = dynamic_cast<CargaAplazable*>(cargas[i]);
            if (a != nullptr)
                cout << "   - " << left << setw(26) << a->getNombre() << right
                     << a->getHorasMinimas() << " h/dia -> cumplio "
                     << diasCumplidos[i] << " de " << DIAS << " dias\n";
        }
        cout << "  ============================================================\n";
    }
};

// ============================================================================
//  Menu
// ============================================================================
int mostrarMenu() {
    cout << "\n  ===== WATTCONTROL - MENU =====\n";
    cout << "  1. Ver cargas del negocio\n";
    cout << "  2. Ver precios de la semana\n";
    cout << "  3. Simular la semana real\n";
    cout << "  4. Ver reporte semanal\n";
    cout << "  0. Salir\n";
    return leerEntero("  Opcion: ");
}

// ============================================================================
//  main: corto y limpio. Crea objetos, muestra el menu y llama metodos.
// ============================================================================
int main() {
    cout << "  *** WattControl - Gestor de energia ***\n\n";
    string nombre = pedirNombre("Nombre del negocio");
    string responsable = pedirNombre("Nombre del responsable");

    Mercado mercado;
    Negocio negocio(nombre, responsable, &mercado);

    // Cargas de la panaderia (viven en el main: agregacion)
    CargaCritica nevera("Cuarto frio", 1.5, 0, 24);
    CargaCritica horno("Horno electrico", 6.0, 4, 9);
    CargaCritica vitrina("Vitrina e iluminacion", 0.8, 6, 21);
    CargaAplazable lavaplatos("Lavaplatos industrial", 2.5, 2, 19);
    CargaAplazable calentador("Calentador de agua", 3.0, 3, 17);
    CargaAplazable lavadora("Lavadora de uniformes", 1.5, 2, 18);

    negocio.agregarCarga(&nevera);
    negocio.agregarCarga(&horno);
    negocio.agregarCarga(&vitrina);
    negocio.agregarCarga(&lavaplatos);
    negocio.agregarCarga(&calentador);
    negocio.agregarCarga(&lavadora);

    int opcion;
    do {
        opcion = mostrarMenu();
        switch (opcion) {
            case 1: negocio.mostrarCargas(); break;
            case 2: mercado.mostrarPrecios(); break;
            case 3: negocio.simularSemana(); break;
            case 4: negocio.mostrarReporte(); break;
            case 0: cout << "  Hasta luego.\n"; break;
            default: cout << "  Opcion no valida.\n";
        }
    } while (opcion != 0);
    return 0;
}
