# TODO: SonarQube — 0 issues + cobertura >90%

Estat capturat: 2026-12-03. Continuar demà.

## Estat actual (Sonar `cstars`)

| Mètrica | Valor |
|---------|--------|
| Issues obertes | **232** |
| Bugs | 3 |
| Code smells | 229 |
| Cobertura | **48,8%** (línies 46,5% / branques 56,1%) |
| Vulnerabilities | 0 |

Dashboard: `SONAR_HOST_URL` + projectKey `cstars` (veure `.env`).

### Desglossament d’issues

| Regla | Qty | Tipus |
|-------|-----|--------|
| `cxx:UndocumentedApi` | 204 | smell MINOR |
| `cppcheck:constParameterPointer` | 12 | smell |
| `cxx:FunctionComplexity` | 7 | smell MAJOR |
| `cppcheck:constVariablePointer` | 3 | smell |
| `cppcheck:resourceLeak` | 2 | **BUG** |
| `cppcheck:nullPointerOutOfResources` | 1 | **BUG** |
| `cppcheck:shadowFunction` | 1 | smell (`abs` a `i18n.c`) |
| `cppcheck:variableScope` | 1 | smell |
| `cxx:FunctionCognitiveComplexity` | 1 | smell CRITICAL |

### Cobertura local (`make coverage`)

- XML global ~65% (inflat amb vendor/tests).
- `src/lib`+`src/models` ~69%.
- **0% instrumentat**: `controllers/`, `views/`, `middleware/`, `main.c`, `envfile.c`, `swh_checker.c`.
- `swh_client.c` enllaçat a `test_readme_sql` però **0% executat**.

Pipeline: `scan.mk` → cppcheck + coverage + `sonar-scanner`. Cobertura = LLVM (`COVERAGE=1`) → `report/coverage.xml`.

---

## Decisions pendents (cal respondre abans d’implementar)

1. **`UndocumentedApi` (204)**  
   - A) Documentar APIs públiques amb Doxygen `/** … */`  
   - B) Ignorar / desactivar la regla a Sonar  

2. **Cobertura >90%**  
   - A) Tests reals de capa HTTP (`controllers` / `views` / `middleware` / `main`)  
   - B) `sonar.coverage.exclusions` dels fitxers difícils + pujar `lib`/`models`  

---

## Pla d’execució (un cop decidit)

1. Fix bugs cppcheck: [`src/lib/envfile.c`](src/lib/envfile.c), [`src/main.c`](src/main.c) (`read_secret` / tty).
2. Fix smells fàcils: const pointers, shadow `abs` a [`src/lib/i18n.c`](src/lib/i18n.c), variableScope.
3. Complexitat: refactor / extrure lògica de [`src/controllers/source_controller.c`](src/controllers/source_controller.c) i similars.
4. UndocumentedApi: segons decisió 1.
5. Cobertura: segons decisió 2 — nous tests Unity i/o exclusions a [`sonar-project.properties`](sonar-project.properties).
6. `make sonarqube` i verificar 0 issues + coverage >90%.

### Tests a afegir (si 2A o parcial)

- `test_envfile`, `test_swh_client` (mock curl), `test_swh_checker`
- Ampliar `i18n`, `readme`, `store`, `db`, `xmalloc`, models (~81–85% → >90%)
- `test_render`, middleware CSRF/session, controllers (o lògica extreta a `lib/`)

---

## Comands útils

```sh
make coverage          # report/coverage.xml
make scan-cppcheck     # report/cppcheck-report.xml
make sonarqube         # cppcheck + coverage + sonar-scanner
```
