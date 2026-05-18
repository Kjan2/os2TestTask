## Сборка

```bash
cmake -S . -B build
cmake --build build
```

## Тесты

```bash
ctest --test-dir build --output-on-failure
```

## Запуск

```bash
./build/resource-monitor-server --port 8080 --static-root frontend/dist
```


```text
http://127.0.0.1:8080
```

## Пересборка фронтенда

```bash
cd frontend
npm install
npm run build
```
