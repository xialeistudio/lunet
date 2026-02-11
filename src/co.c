#include "co.h"

#include <lauxlib.h>

/* Registry-based anchor table to prevent GC of yielded coroutines */
static char lunet_co_anchor_key;

static void lunet_co_anchor(lua_State *L) {
  /* L's stack top must be the thread to anchor */
  lua_pushlightuserdata(L, &lunet_co_anchor_key);
  lua_rawget(L, LUA_REGISTRYINDEX);
  if (lua_isnil(L, -1)) {
    lua_pop(L, 1);
    lua_newtable(L);
    lua_pushlightuserdata(L, &lunet_co_anchor_key);
    lua_pushvalue(L, -2);
    lua_rawset(L, LUA_REGISTRYINDEX);
  }
  lua_pushvalue(L, -2); /* push the thread */
  lua_pushboolean(L, 1);
  lua_rawset(L, -3);
  lua_pop(L, 1); /* pop anchor table */
}

void lunet_co_unanchor(lua_State *co) {
  lua_pushlightuserdata(co, &lunet_co_anchor_key);
  lua_rawget(co, LUA_REGISTRYINDEX);
  if (!lua_isnil(co, -1)) {
    lua_pushthread(co);
    lua_pushnil(co);
    lua_rawset(co, -3);
  }
  lua_pop(co, 1);
}

int lunet_spawn(lua_State *L) {
  luaL_checktype(L, 1, LUA_TFUNCTION);
  // create new coroutine
  lua_State *co = lua_newthread(L);

  // copy function to new coroutine
  lua_pushvalue(L, 1);
  lua_xmove(L, co, 1);

  // start coroutine
  int status = lua_resume(co, 0);
  if (status == LUA_YIELD) {
    lunet_co_anchor(L); /* thread is on top of L's stack */
  } else if (status != LUA_OK) {
    fprintf(stderr, "Coroutine error: %s\n", lua_tostring(co, -1));
  }

  // pop coroutine
  lua_pop(L, 1);

  return 0;
}

int lunet_ensure_coroutine(lua_State *L, const char *func_name) {
  if (lua_pushthread(L)) {
    lua_pop(L, 1);
    lua_pushfstring(L, "%s must be called from coroutine", func_name);
    return lua_error(L);
  }
  lua_pop(L, 1); /* pop the thread pushed by lua_pushthread */
  if (!lua_isyieldable(L)) {
    lua_pushfstring(L, "%s called in non-yieldable context", func_name);
    return lua_error(L);
  }
  return 0;
}