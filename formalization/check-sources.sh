#!/usr/bin/env bash
set -euo pipefail

# Run from the repository root. Review the mapping before revising a digest.
check() {
  printf '%s (%s): ' "$1" "$2"
  sed -n "$2" "$1" | sha256sum --check <(printf '%s  -\n' "$3")
}

check app/src/api.cpp '60,63p;69,70p' adae8cf3ad830e116b710f12944c290c68b3a39a4bb7231f14a7e5c70c2ad8df
check app/src/collection.cpp '24p;28p;55p;59,61p' 5d896131c167f41cf6ee0c1179af499fff245b4a7ef2141877b0b21b44fb625c
check app/src/media.cpp '19,23p;27,30p;32p;55p' 5a1eb6bc31b810d561aef63e4ce9a062cff83a57e897ee5bdf94aecea382fe51
check app/src/game_services.cpp '50,60p;89,93p;196p;214p;224p;227p;229p;234,235p' 0a4bce069df900209b9a25b5ce8c282f03dd3ea68488601667fd1f326833388d
check app/src/economy.cpp '188,192p' 07933b8021f9f74c8bc2e8eace8b67aa0a4cafaff06a4f8e968ab94f8a0107a4
check app/src/matchmaking.cpp '69,79p;108,112p' 96327041e9bf5f5123fda3058f6e62b5d11a0a34b716d09149201f0fb73ee091
check app/src/save_crash.cpp '53,63p;140,152p;180,182p;193,197p;350p;449p' a0872ef5b554e39160687d8e31a836ccdcacace14faee55a694009004f1ea4f2
check gameserver/src/udp_protocol.hpp '47,59p' 85d24a4d5be1dfb0ff2ac1d2c9d0babe271830944b3d653a177f5cca37167f1d
check gameserver/src/udp_server.cpp '301,306p;529,535p;540,543p;560,563p' 64178c34d4c5be1f43340bf2490c26c77fe9890cfae7b8f6df6aa5df99cfce36
check src/store.cpp '38,64p' f30f9dd75f164e6c69f31c7d75256be764ace1642c9460b2dbd34bdc60a2525d
check src/main.cpp '17p' c9670eb7924893b6c6da5eb0299e1d984079f60b166da2ff514012bb4f58cd84
check openapi.yaml '110,135p;154,156p;332,343p;670,679p;752,758p;898,928p' 0f347f4352c4397acd5493635da4f4296e08ab4f8dcce0b357b5945efc1b4400
check design.md '3,8p;93,96p;125,132p' be0d6d431c3b31461cde108c7184fbe26f7fc1f2fa87a8014fb83754099b6018
