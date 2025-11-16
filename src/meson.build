sources = [
  'server.cpp'
]

exe_server = executable(
  'server',
  'server.cpp',
  install: true
)

test('basic', exe_server)


exe_client = executable(
  'client',
  'client.cpp',
  install: true
)

test('basic', exe_client)
