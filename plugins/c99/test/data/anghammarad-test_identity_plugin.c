/*
 * Anghammarad - The Distributed Mail Server
 *
 * Copyright (C) 2026 Tom Cully <mail@tomcully.com>
 * Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
 */

/*
 * The identity plugin the tests load through the real loader: written in C, so the ABI header is proven to be C. Its
 * accounts are fixed, and some logins make it misbehave as a broken plugin might (auth_plugin_identity_test.cpp):
 *
 *   check_password  alice/right accepted at once; "later" accepted from a posted task; "never" not answered;
 *                   "twice" answered twice; "bad" a verdict out of range; "wrongkind" an account state;
 *                   "mailonly" accepted for mail and refused for the web; "where" accepted, the client's address its
 *                   subject; anything else refused.
 *   check_token     "tok-ok" accepted with two scopes; "http:<url>" accepted as the body of a GET of <url> that
 *                   answers 200; anything else refused.
 *   account_state   sub-alice enabled, sub-gone gone, sub-never not answered, anything else disabled.
 *   find_people     alice and bob by login prefix, at most the limit; "many" both whatever the limit; "down" not
 *                   answered, saying why.
 *
 * Its settings choose how it starts: "refuse" returns no table, "abi: 2" a table of another version, "missing" a
 * table without find_people.
 */

#include <stdlib.h>
#include <string.h>

#include "anghammarad/plugin/identity.h"

typedef struct plugin {
  ang_identity_plugin table;
  const ang_identity_host* host;
} plugin;

typedef struct task {
  plugin* self;
  uint64_t request;
} task;

static ang_str str(const char* text) {
  ang_str out;
  out.data = text;
  out.size = strlen(text);
  return out;
}

static int is(ang_str text, const char* word) {
  const size_t size = strlen(word);
  return text.size == size && (size == 0 || memcmp(text.data, word, size) == 0);
}

static int starts(ang_str text, const char* prefix) {
  const size_t size = strlen(prefix);
  return text.size >= size && memcmp(text.data, prefix, size) == 0;
}

static int has(ang_str text, const char* word) {
  const size_t size = strlen(word);
  for (size_t i = 0; i + size <= text.size; ++i) {
    if (memcmp(text.data + i, word, size) == 0) return 1;
  }
  return 0;
}

static void say(plugin* self, uint64_t request, int32_t verdict, ang_str subject, const char* why) {
  ang_principal answer;
  memset(&answer, 0, sizeof answer);
  answer.verdict = verdict;
  answer.subject = subject;
  if (why != NULL) answer.why = str(why);
  self->host->answer_principal(self->host->context, request, &answer);
}

static void answer_later(void* argument) {
  task* later = (task*)argument;
  say(later->self, later->request, ANG_ACCEPTED, str("sub-later"), NULL);
  free(later);
}

static void fetched(void* argument, const ang_http_response* response) {
  task* fetch = (task*)argument;
  if (response->status == 200) {
    say(fetch->self, fetch->request, ANG_ACCEPTED, response->body, NULL);
  } else {
    say(fetch->self, fetch->request, ANG_UNAVAILABLE, str(""), "the token server did not answer 200");
  }
  free(fetch);
}

static void check_token(void* instance, uint64_t request, ang_str token, uint32_t deadline_ms) {
  plugin* self = (plugin*)instance;
  if (is(token, "tok-ok")) {
    ang_str scopes[2];
    scopes[0] = str("mail");
    scopes[1] = str("admin");
    ang_principal answer;
    memset(&answer, 0, sizeof answer);
    answer.verdict = ANG_ACCEPTED;
    answer.subject = str("sub-token");
    answer.scopes = scopes;
    answer.scope_count = 2;
    self->host->answer_principal(self->host->context, request, &answer);
  } else if (starts(token, "http:")) {
    task* fetch = (task*)malloc(sizeof *fetch);
    fetch->self = self;
    fetch->request = request;
    ang_http_field accept;
    accept.name = str("Accept");
    accept.value = str("text/plain");
    ang_http_request get;
    memset(&get, 0, sizeof get);
    get.method = str("GET");
    get.url.data = token.data + 5;
    get.url.size = token.size - 5;
    get.fields = &accept;
    get.field_count = 1;
    get.deadline_ms = deadline_ms;
    self->host->http(self->host->context, &get, fetched, fetch);
  } else {
    say(self, request, ANG_REFUSED, str(""), "unknown token");
  }
}

static void check_password(void* instance, uint64_t request, ang_str login, ang_str password, int32_t purpose, ang_str client, uint32_t deadline_ms) {
  plugin* self = (plugin*)instance;
  (void)deadline_ms;
  if (is(login, "alice")) {
    if (is(password, "right")) {
      say(self, request, ANG_ACCEPTED, str("sub-alice"), NULL);
    } else {
      say(self, request, ANG_REFUSED, str(""), "wrong password");
    }
  } else if (is(login, "later")) {
    task* later = (task*)malloc(sizeof *later);
    later->self = self;
    later->request = request;
    self->host->post(self->host->context, answer_later, later);
  } else if (is(login, "never")) {
    /* No answer. */
  } else if (is(login, "twice")) {
    say(self, request, ANG_ACCEPTED, str("sub-twice"), NULL);
    say(self, request, ANG_REFUSED, str(""), "the second answer");
  } else if (is(login, "bad")) {
    say(self, request, 7, str("sub-bad"), NULL);
  } else if (is(login, "wrongkind")) {
    self->host->answer_state(self->host->context, request, ANG_ENABLED);
  } else if (is(login, "where")) {
    say(self, request, ANG_ACCEPTED, client, NULL);
  } else if (is(login, "mailonly")) {
    if (purpose == ANG_PURPOSE_MAIL) {
      say(self, request, ANG_ACCEPTED, str("sub-mailonly"), NULL);
    } else {
      say(self, request, ANG_REFUSED, str(""), "an app password is for mail only");
    }
  } else {
    say(self, request, ANG_REFUSED, str(""), "no such login");
  }
}

static void account_state(void* instance, uint64_t request, ang_str subject, uint32_t deadline_ms) {
  plugin* self = (plugin*)instance;
  (void)deadline_ms;
  if (is(subject, "sub-never")) return;
  const int32_t state = is(subject, "sub-alice") ? ANG_ENABLED : is(subject, "sub-gone") ? ANG_GONE : ANG_DISABLED;
  self->host->answer_state(self->host->context, request, state);
}

static void find_people(void* instance, uint64_t request, ang_str prefix, uint32_t limit, uint32_t deadline_ms) {
  plugin* self = (plugin*)instance;
  (void)deadline_ms;
  ang_people answer;
  memset(&answer, 0, sizeof answer);
  if (is(prefix, "down")) {
    answer.why = str("the directory is down");
    self->host->answer_people(self->host->context, request, &answer);
    return;
  }
  ang_person everyone[2];
  everyone[0].subject = str("sub-alice");
  everyone[0].login = str("alice");
  everyone[0].display_name = str("Alice Example");
  everyone[0].state = ANG_ENABLED;
  everyone[1].subject = str("sub-bob");
  everyone[1].login = str("bob");
  everyone[1].display_name = str("Bob Example");
  everyone[1].state = ANG_DISABLED;
  ang_person found[2];
  size_t count = 0;
  const int many = is(prefix, "many");
  for (size_t i = 0; i < 2; ++i) {
    const ang_str login = everyone[i].login;
    if (many || (login.size >= prefix.size && (prefix.size == 0 || memcmp(login.data, prefix.data, prefix.size) == 0))) {
      if (!many && count >= limit) break;
      found[count++] = everyone[i];
    }
  }
  answer.answered = 1;
  answer.people = found;
  answer.count = count;
  self->host->answer_people(self->host->context, request, &answer);
}

static void stop(void* instance) {
  plugin* self = (plugin*)instance;
  self->host->log(self->host->context, ANG_LOG_INFO, str("the test plugin stopped"));
  free(self);
}

/* The tables a plugin that should not be used hands back: constant, so nothing is left for the host to free. */
static const ang_identity_plugin other_version = {2u, NULL, {"test", 4}, check_token, check_password, account_state, find_people, stop};
static const ang_identity_plugin missing_function = {
    ANGHAMMARAD_IDENTITY_ABI_VERSION, NULL, {"test", 4}, check_token, check_password, account_state, NULL, stop};

__attribute__((visibility("default"))) const ang_identity_plugin* anghammarad_identity_plugin_v1(const ang_identity_host* host) {
  if (has(host->settings, "refuse")) {
    host->log(host->context, ANG_LOG_ERROR, str("the test plugin was told to refuse"));
    return NULL;
  }
  if (has(host->settings, "abi: 2")) return &other_version;
  if (has(host->settings, "missing")) return &missing_function;
  plugin* self = (plugin*)calloc(1, sizeof *self);
  self->host = host;
  self->table.abi_version = ANGHAMMARAD_IDENTITY_ABI_VERSION;
  self->table.instance = self;
  self->table.name = str("test");
  self->table.check_token = check_token;
  self->table.check_password = check_password;
  self->table.account_state = account_state;
  self->table.find_people = find_people;
  self->table.stop = stop;
  host->log(host->context, ANG_LOG_INFO, str("the test plugin started"));
  return &self->table;
}
