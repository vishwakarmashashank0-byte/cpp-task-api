# Tests

Build and run the API, then check these cases:

```bash
g++ -std=c++17 -O2 -o task-api main.cpp && ./task-api
```

1. `GET /health` returns `200` and `{"status":"UP"}`.
2. `POST /api/auth/login` with demo credentials returns a token; wrong password returns `401 INVALID_CREDENTIALS`.
3. `POST /api/tasks` without a token returns `401 UNAUTHORIZED`.
4. `POST /api/tasks` with `Authorization: Bearer <token>` and `{"title":"x","priority":"urgent"}` returns `422 VALIDATION_ERROR` with details.
5. Create a valid task, then `GET /api/tasks?q=learn&page=1&limit=5` returns `data` plus `pagination`.
6. `PUT` and `DELETE /api/tasks/{id}` with the token update/remove the task; unknown id returns `404 NOT_FOUND`.

```bash
TOKEN=$(curl -s -X POST localhost:8082/api/auth/login -H 'Content-Type: application/json' -d '{"email":"demo@example.com","password":"demo1234"}' | python3 -c 'import sys,json;print(json.load(sys.stdin)["token"])')
curl -s localhost:8082/api/tasks -H "Authorization: Bearer $TOKEN" -H 'Content-Type: application/json' -d '{"title":"Learn Catch2","priority":"high"}'
```

Next learning step: extract validation/token code into headers and add Catch2/GoogleTest unit tests, plus real HS256 JWT via OpenSSL.
