// Tests natifs de la zone verte de ModbusLib cote banc (CRC, validite,
// construction de trame). Lancer : pio test -e native
//
// Meme protocole que le tapis : le vecteur de reference est la trame reelle
// emise par un tapis et capturee par CE banc le 03/09/2026 (log RAWTIME de
// l'enquete RS485) - requete de detection batterie, adresse 0x81.
#include <unity.h>

#include "ModbusLib.h"

static const uint8_t kTrameReelle[8] = {0x81, 0x03, 0x00, 0x38, 0x00, 0x01, 0x1A, 0x07};

// Vecteur Modbus RTU standard (fonction 0x03, adresse esclave brute, sans le
// decalage +0x80 propre au BMS tapis) : exemple documente dans le guide
// applicatif Modbus Serial Line (esclave 0x11, adresse depart 0x006B, 3
// registres) - independant de notre implementation, utile pour verifier
// modbus_build_standard_read_frame() qui n a pas de vecteur "tapis" propre.
static const uint8_t kTrameModbusStandard[8] = {0x11, 0x03, 0x00, 0x6B, 0x00, 0x03, 0x76, 0x87};

void setUp() {}
void tearDown() {}

void test_crc16_vecteur_reel()
{
  TEST_ASSERT_EQUAL_HEX16(0x071A, calculateCRC16(kTrameReelle, 6));
}

void test_trame_reelle_valide()
{
  TEST_ASSERT_TRUE(modbus_frame_has_valid_crc(kTrameReelle, sizeof(kTrameReelle)));
}

void test_octet_corrompu_rejete()
{
  uint8_t corrompue[8];
  for (size_t i = 0; i < sizeof(corrompue); i++)
  {
    corrompue[i] = kTrameReelle[i];
  }
  corrompue[3] ^= 0x01;
  TEST_ASSERT_FALSE(modbus_frame_has_valid_crc(corrompue, sizeof(corrompue)));
}

void test_trame_trop_courte_rejetee()
{
  TEST_ASSERT_FALSE(modbus_frame_has_valid_crc(kTrameReelle, 3));
  TEST_ASSERT_FALSE(modbus_frame_has_valid_crc(nullptr, 8));
}

void test_build_read_frame_reproduit_la_trame_reelle()
{
  // Meme contrat que cote tapis : id LOGIQUE en entree, 0x80 ajoute par la
  // lib. Construire la requete de detection de la batterie 1 doit donner
  // exactement la trame capturee sur le fil.
  uint8_t construite[8] = {0};
  const int longueur = modbus_build_read_frame(construite, 1, 0x0038, 1);
  TEST_ASSERT_EQUAL_INT(8, longueur);
  TEST_ASSERT_EQUAL_HEX8_ARRAY(kTrameReelle, construite, 8);
}

void test_build_standard_read_frame_reproduit_le_vecteur_modbus()
{
  // Adresse esclave brute (pas de +0x80) : c'est la difference de contrat
  // avec modbus_build_read_frame, verifiee ici sur un vecteur externe.
  uint8_t construite[8] = {0};
  const int longueur = modbus_build_standard_read_frame(construite, 0x11, 0x006B, 3);
  TEST_ASSERT_EQUAL_INT(8, longueur);
  TEST_ASSERT_EQUAL_HEX8_ARRAY(kTrameModbusStandard, construite, 8);
}

int main()
{
  UNITY_BEGIN();
  RUN_TEST(test_crc16_vecteur_reel);
  RUN_TEST(test_trame_reelle_valide);
  RUN_TEST(test_octet_corrompu_rejete);
  RUN_TEST(test_trame_trop_courte_rejetee);
  RUN_TEST(test_build_read_frame_reproduit_la_trame_reelle);
  RUN_TEST(test_build_standard_read_frame_reproduit_le_vecteur_modbus);
  return UNITY_END();
}
