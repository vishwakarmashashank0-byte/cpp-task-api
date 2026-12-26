# C++ Task API

An advanced-level **learning project** — I am currently learning backend development, so this is honest practice code, not a production service. Data is in memory and resets on restart. Linux/macOS (POSIX sockets).

## Features

- Auth/JWT concept: `POST /api/auth/login` issues a signed, expiring token; writes require `Authorization: Bearer <token>`. To avoid an OpenSSL dependency this is a learning token, not a production HS256 JWT yet — that upgrade is listed below.
- Validation: title 3–100 chars, `done` boolean, `priority` in `low|medium|high` (422 with details)
- Pagination & search: `GET /api/tasks?q=learn&page=1&limit=5&done=false`
- Consistent error handling: `{ "error": { "code", "message", "details" } }`
- Frontend UI in [`frontend/index.html`](frontend/index.html): login, search, pagination, add/delete
- Test cases in [`tests/README.md`](tests/README.md)

## Architecture

```
frontend/index.html --fetch + Bearer token--> main.cpp (POSIX sockets, no dependencies)
                                                |- signToken / verifyToken (learning hash)
                                                |- validateTask()
                                                |- in-memory vector<Task>
```

## Build & run

```bash
g++ -std=c++17 -O2 -o task-api main.cpp && ./task-api
# http://localhost:8082/health
```

Demo login: `demo@example.com` / `demo1234`. Set `JWT_SECRET` and `PORT` via environment in real deployments.

## API

| Method | Path | Auth |
|---|---|---|
| GET | `/health` | No |
| POST | `/api/auth/login` | No |
| GET | `/api/tasks?q=&page=&limit=&done=` | No |
| GET | `/api/tasks/{id}` | No |
| POST | `/api/tasks` | Yes |
| PUT | `/api/tasks/{id}` | Yes |
| DELETE | `/api/tasks/{id}` | Yes |

## Tests

See [`tests/README.md`](tests/README.md) for API test cases; next step is Catch2/GoogleTest unit tests.

## Learning next

- Real HS256 JWT with OpenSSL, a JSON library (nlohmann/json), Crow/Drogon framework
- Database persistence, hashed passwords, HTTPS deployment

Part of my [backend-learning-projects](https://github.com/vishwakarmashashank0-byte/backend-learning-projects) series.
