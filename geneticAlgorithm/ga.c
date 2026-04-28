#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define ITEMS_COUNT 26
#define MAX_NAME 25
#define MAX_DIGITS 15
#define LINE_LEN 50
#define MAX_TOTAL_WEIGHT 6404180
#define UNIQUE_PAIRS ((ITEMS_COUNT - 2) * (ITEMS_COUNT - 3) / 2)

struct Item {
    int id;
    char name[MAX_NAME];
    int weight;
    int value;
};

struct Item items[ITEMS_COUNT];

// ==================== helperki ==================== //

// usuwa spacje z cstringa
void rmSpaces(char *str) {
    char *ch = str;
    while (*str) {
        if (*str != ' ')
            *ch++ = *str;
        str++;
    }
    *ch = '\0';
}

// zamiana zmiennych int
void swap(int *a, int *b) {
    int tmp = *a;
    *a = *b;
    *b = tmp;
}

// czy w przedziale [a, b]
int between(double x, double a, double b) {
    return (x >= a) && (x <= b);
}

// losowa liczba z przedziału (0, 1)
double rand01() {
    return ((double)rand() + 1.0) / ((double)RAND_MAX + 2.0);
}

// funkcja przystosowania
int adaptEval(char *chromosome) {
    int totalWeight = 0, totalValue = 0;
    for (int i = 0; i < ITEMS_COUNT; i++) {
        if(chromosome[i] == 1) {
            totalWeight += items[i].weight;
            totalValue += items[i].value;
        }
    }
    if (totalWeight > MAX_TOTAL_WEIGHT)
        totalValue = 0;
    return totalValue;
}

// wypełnia koło ruletki
void fillTheWheel(int *adaptEvals, double *wheel, const int N, long long sumEvals) {
    double sum = 0.0;
    for (int i = 0; i < N; i++) {
        sum += (double)adaptEvals[i] / (double)sumEvals;
        wheel[i] = sum;
    }
    wheel[N - 1] = 1.0; // łatka na błąd liczb zmiennoprzecinkowych
}

// losowy wybór rodzica z koła, binary search
int wheelSelect(double *wheel, const int N) {
    double hit = rand01();
    int l = 0, r = N - 1;
    while (l < r) {
        int mid = (l + r) / 2;
        if (wheel[mid] < hit)
            l = mid + 1;
        else
            r = mid;
    }
    return l;
}

// krzyżowanie jednopunktowe
void singlePointCrossover(char *parentA, char *parentB, char *childA, char *childB) {
    int point = (rand() % (ITEMS_COUNT - 1)) + 1;
    for (int i = 0; i < point; i++) {
        childA[i] = parentA[i];
        childB[i] = parentB[i];
    }
    for (int i = point; i < ITEMS_COUNT; i++) {
        childA[i] = parentB[i];
        childB[i] = parentA[i];
    }
}

// wszystkie możliwe pary punktów dla krzyżowania dwupunktowego
char pointPairs[UNIQUE_PAIRS][2];
void initDPC() {
    int it = 0;
    for (int i = 1; i <= ITEMS_COUNT - 1; i++) {
        for (int j = i + 2; j <= ITEMS_COUNT - 1; j++) {
            pointPairs[it][0] = i;
            pointPairs[it][1] = j;
            it++;
        }
    }
}

// krzyżowanie dwupunktowe
void doublePointCrossover(char *parentA, char *parentB, char *childA, char *childB) {
    int hit = rand() % UNIQUE_PAIRS;
    int point1 = pointPairs[hit][0];
    int point2 = pointPairs[hit][1];
    for (int i = 0; i < point1; i++) {
        childA[i] = parentA[i];
        childB[i] = parentB[i];
    }
    for (int i = point1; i < point2; i++) {
        childA[i] = parentB[i];
        childB[i] = parentA[i];
    }
    for (int i = point2; i < ITEMS_COUNT; i++) {
        childA[i] = parentA[i];
        childB[i] = parentB[i];
    }
}

// mutacja losowego genu w chromosomie
void mutate(char *chromosome) {
    int point = rand() % ITEMS_COUNT;
    chromosome[point] ^= 1;
}

// ==================== program ==================== //

int main(int argc, char **argv) {

    // ==================== wczytanie pliku ==================== //

    FILE *f = fopen("problem_plecakowy_dane.csv", "r");
    if (!f) {
        puts("Nie udalo sie otworzyc pliku");
        return 1;
    }
    char line[LINE_LEN];
    fgets(line, LINE_LEN, f);
    char w[MAX_DIGITS], v[MAX_DIGITS];
    for (int i = 0; i < ITEMS_COUNT; i++) {
        fgets(line, LINE_LEN, f);
        sscanf(line, "%d\t%[^\t]\t%[^\t]\t%[^\n]", &items[i].id, items[i].name, w, v);
        rmSpaces(w); rmSpaces(v);
        items[i].weight = atoi(w);
        items[i].value = atoi(v);
    }
    fclose(f);

    if (argc != 7) {
        printf("Oczekiwano 6 argumentow\nUzycie: %s Pc Pm N T Ms Mc\n\
np.: %s 0.6 0.01 50 500 r 1\n\
gdzie:\nPc - prawdopodobienstwo krzyzowania\n\
Pm - prawdopodobienstwo mutacji\n\
N - wielkosc populacji\n\
T - liczba iteracji\n\
Ms - metoda selekcji (r - ruletka, t - turnejowa)\n\
Mc - metoda krzyzowania (1 - jednopunktowe, 2 - dwupunktowe)\n",
               argv[0], argv[0]);
        return 1;
    }
    const double Pc = atof(argv[1]);    // prawdopodobieństwo krzyżowania
    const double Pm = atof(argv[2]);    // prawdopodobieństwo mutacji
    const int N = atoi(argv[3]);        // wielkość populacji
    const int T = atoi(argv[4]);        // liczba iteracji
    if (!between(Pc, 0.0, 1.0) || !between(Pm, 0.0, 1.0) || N < 2 || T <= 0 ||
        (strcmp(argv[5], "r") != 0 && strcmp(argv[5], "t") != 0) ||
        (strcmp(argv[6], "1") != 0 && strcmp(argv[6], "2") != 0)) {
        puts("Podano niepoprawne wartosci parametrow");
        return 1;
    }
    const char Ms = *argv[5];
    const char Mc = *argv[6];

    if (Mc == '2') initDPC();

    // ==================== populacja początkowa ==================== //
    
    // przechowujemy tylko 0 lub 1 więc typ char wystarcza
    char (*population)[ITEMS_COUNT] = malloc(N * ITEMS_COUNT);
    if (!population) {
        puts("Blad alokacji pamieci");
        return 1;
    }
    srand(time(NULL));

    for (int i = 0; i < N; i++) {
        int currentWeight = 0;
        int randomised[ITEMS_COUNT];
        for (int j = 0; j < ITEMS_COUNT; j++)
            randomised[j] = j;
        for (int j = ITEMS_COUNT - 1; j > 0; j--) {
            int r = rand() % (j + 1);
            swap(&randomised[j], &randomised[r]);
        }
        for (int j = 0; j < ITEMS_COUNT; j++) {
            int itemId = randomised[j];
            if (currentWeight + items[itemId].weight <= MAX_TOTAL_WEIGHT) {
                population[i][itemId] = 1;
                currentWeight += items[itemId].weight;
            }
            else
                population[i][itemId] = 0;
        }
    }

    // ==================== inicjalizacja zmiennych do AG ==================== //

    // najlepiej i najgorzej przystosowane chromosomy i wartości
    int bestGlobalVal = -1, worstGlobalVal = -1;
    char bestGlobalGenotype[ITEMS_COUNT];
    char worstGlobalGenotype[ITEMS_COUNT];
    // najlepsze wartości przystosowania dla każdej iteracji
    int *bestVals = malloc(sizeof(int) * T);
    // średnia średnich wartości przystosowania w populacji we wszystkich iteracjach 
    double meanGlobalVal = 0;
    // dodatkowy bufor na nowe pokolenie tworzone w danej iteracji
    char (*newPopulation)[ITEMS_COUNT] = malloc(N * ITEMS_COUNT);
    // reprezentacja koła ruletki, jeśli metoda turniejowa wheel == NULL
    double *wheel = (Ms == 'r') ? malloc(sizeof(double) * N) : NULL;
    // adaptEval używany tak często, że wygenerowanie raz dla całej populacji w każdej iteracji jest dużą optymalizacją
    int *adaptEvals = malloc(sizeof(int) * N);
    long long sumEvals = 0;
    if (!bestVals || !newPopulation || !adaptEvals || (Ms == 'r' && !wheel)) {
        puts("Blad alokacji pamieci");
        free(population); free(bestVals); free(newPopulation); free(adaptEvals); free(wheel);
        return 1;
    }

    // ==================== algorytm genetyczny ==================== //
    
    // średnie przystosowanie w populacji początkowej nie wliczane do statystyk
    for (int i = 0; i < N; i++) {
        adaptEvals[i] = adaptEval(population[i]);
        sumEvals += adaptEvals[i];
    }
    // pomiar czasu dotyczy tylko głównej pętli algorytmu genetycznego
    clock_t begin = clock();
    for (int iter = 0; iter < T; iter++) {
        if (sumEvals == 0) {
            puts("Wszystkie osobniki sa kompletnie nieprzystosowane, abort");
            free(bestVals); free(adaptEvals); free(wheel); free(population); free(newPopulation);
            return 1;
        }
        // najlepsze i najgorsze aktualne przystosowanie
        int bestVal = adaptEvals[0], worstVal = adaptEvals[0];
        char *bestGenotype = population[0], *worstGenotype = population[0];
        for (int i = 1; i < N; i++) {
            if (adaptEvals[i] > bestVal) {
                bestVal = adaptEvals[i];
                bestGenotype = population[i];
            }
            if (adaptEvals[i] < worstVal) {
                worstVal = adaptEvals[i];
                worstGenotype = population[i];
            }
        }
        bestVals[iter] = bestVal;
        if (bestVal > bestGlobalVal) {
            bestGlobalVal = bestVal;
            memcpy(bestGlobalGenotype, bestGenotype, sizeof(bestGlobalGenotype));
        }
        if (worstGlobalVal == -1 || worstVal < worstGlobalVal) {
            worstGlobalVal = worstVal;
            memcpy(worstGlobalGenotype, worstGenotype, sizeof(worstGlobalGenotype));
        }
        if (Ms == 'r') fillTheWheel(adaptEvals, wheel, N, sumEvals);
        // tworzenie nowej populacji
        for (int i = 0; i < N; i += 2) {
            int parentA = -1, parentB = -1;
            // metoda ruletkowa
            if (Ms == 'r') {
                parentA = wheelSelect(wheel, N);
                parentB = wheelSelect(wheel, N);
            }
            // metoda turniejowa, wielkość grupy to 3 lub 2 (gdy populacja bardzo mała)
            else {
                for (int j = 0; j < (N > 20 ? 3 : 2); j++) {
                    int a = rand() % N;
                    int b = rand() % N;
                    if (parentA == -1 || adaptEvals[a] > adaptEvals[parentA])
                        parentA = a;
                    if (parentB == -1 || adaptEvals[b] > adaptEvals[parentB])
                        parentB = b;
                }
            }
            // wskaźniki do istniejących chromosomów rodziców
            char *pA = population[parentA];
            char *pB = population[parentB];
            // wskaźniki do pustych chromosomów w tablicy nowego pokolenia
            char *cA = newPopulation[i];
            char *cB = newPopulation[i + 1 < N ? i + 1 : 0];
            // jeśli liczba dzieci nieparzysta ostatnie dziecko zastąpi pierwsze
            // krzyżowanie z prawdopodobieństwem Pc
            if (rand01() < Pc) {
                if (Mc == '1')
                    singlePointCrossover(pA, pB, cA, cB);
                else
                    doublePointCrossover(pA, pB, cA, cB);
            } else {
                // jeśli nie nastąpiło krzyżowanie, dzieci są kopiami rodziców
                memcpy(cA, pA, sizeof(population[0]));
                memcpy(cB, pB, sizeof(population[0]));
            }
            // mutacja u dzieci z prawdopodobieństwem Pm
            if (rand01() < Pm)
                mutate(cA);
            if (rand01() < Pm)
                mutate(cB);
        }
        // nadpisanie populacji - podmiana wskaźnika
        char (*tmp)[ITEMS_COUNT] = population;
        population = newPopulation;
        newPopulation = tmp;
        // wyznaczenie wartości przystosowania w nowym pokoleniu
        sumEvals = 0;
        for (int i = 0; i < N; i++) {
            adaptEvals[i] = adaptEval(population[i]);
            sumEvals += adaptEvals[i];
        }
        // sumowanie średnich wartości przystosowania w iteracji / liczba iteracji
        meanGlobalVal += (double)sumEvals / (double)N / (double)T;
    }
    // policzenie masy najlepszego i najgorszego plecaka
    int bestGlobalWeight = 0, worstGlobalWeight = 0;
    for (int i = 0; i < ITEMS_COUNT; i++) {
        if (bestGlobalGenotype[i])
            bestGlobalWeight += items[i].weight;
        if (worstGlobalGenotype[i])
            worstGlobalWeight += items[i].weight;
    }
    clock_t end = clock();
    double timeSpent = (double)(end - begin) / CLOCKS_PER_SEC;
    
    // ==================== zapis wyników do pliku ==================== //
    
    FILE *out = fopen("wyniki.csv", "w");
    if (!out) {
        puts("Nie udalo sie utworzyc pliku wynikowego");
    } else {
        // nagłówek
        fprintf(out, "bestValue;bestWeight;bestGenotype;worstValue;worstWeight;worstGenotype;mean;time;bestValuesPerIter\n");
        // najlepszy plecak - wartość, masa i zawartość jako ciąg bitów
        fprintf(out, "%d;%d;", bestGlobalVal, bestGlobalWeight);
        for (int i = 0; i < ITEMS_COUNT; i++)
            fprintf(out, "%d", bestGlobalGenotype[i]);
        fprintf(out, ";");
        // najgorszy plecak - wartość, masa i zawartość jako ciąg bitów
        fprintf(out, "%d;%d;", worstGlobalVal, worstGlobalWeight);
        for (int i = 0; i < ITEMS_COUNT; i++)
            fprintf(out, "%d", worstGlobalGenotype[i]);
        fprintf(out, ";");
        // średnia
        fprintf(out, "%.2f;", meanGlobalVal);
        // czas wykonania i najlepsze rozwiązanie w pierwszym pokoleniu
        fprintf(out, "%.3f;%d\n", timeSpent, bestVals[0]);
        // kolejne wiersze: pozostałe najlepsze rozwiązania
        for (int i = 1; i < T; i++)
            fprintf(out, ";;;;;;;;%d\n", bestVals[i]);
        fclose(out);
        puts("Wyniki zapisano do wyniki.csv");
    }
    free(bestVals); free(adaptEvals); free(wheel); free(population); free(newPopulation);
    return 0;
}