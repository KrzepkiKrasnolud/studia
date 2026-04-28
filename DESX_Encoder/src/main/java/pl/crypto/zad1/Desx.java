//Hanna Dudek 251508, Jakub Smyczyński 251631
package pl.crypto.zad1;

public class Desx {

    private static long encryptBlock(long block64, String keyInt, long[] subkeys, String keyExt) {
        byte[] keyIntBytes = keyInt.getBytes();
        long keyIntLong = HelperFunctions.bytesToLong(keyIntBytes);
        long encryptedBlock = Des.encryptBlock(block64 ^ keyIntLong, subkeys);
        byte[] keyExtBytes = keyExt.getBytes();
        long keyExtLong = HelperFunctions.bytesToLong(keyExtBytes);
        return encryptedBlock ^ keyExtLong;
    }

    private static long decryptBlock(long block64, String keyInt, long[] subkeys, String keyExt) {
        return encryptBlock(block64, keyExt, HelperFunctions.reverseSubkeys(subkeys), keyInt);
    }

    public static long[] encryptor(byte[][] blocks, String keyInt, long[] subkeys, String keyExt) {
        long[] encryptedMsg = new long[blocks.length];
        for (int i = 0; i < blocks.length; i++) {
            long encryptedBlock = encryptBlock(HelperFunctions.bytesToLong(blocks[i]), keyInt, subkeys, keyExt);
            encryptedMsg[i] = encryptedBlock;
        }
        return encryptedMsg;
    }

    public static byte[] decryptor(long[] encryptedMsg, String keyInt, long[] subkeys, String keyExt) {
        byte[] encryptedMsgBytes = HelperFunctions.longArrayToBytes(encryptedMsg);
        int len = encryptedMsgBytes.length;
        byte[] lastBlockBytes = new byte[8];
        System.arraycopy(encryptedMsgBytes, len - 8, lastBlockBytes, 0, 8);
        long lastBlock = HelperFunctions.bytesToLong(lastBlockBytes);
        lastBlock = decryptBlock(lastBlock, keyInt, subkeys, keyExt);
        int zeroes = (int) lastBlock;
        len = len - 8 - zeroes;
        byte[] decryptedMsg = new byte[len];
        for (int i = 0; i < encryptedMsg.length - 1; i++) {
            long encryptedBlock = encryptedMsg[i];
            long decryptedBlock = decryptBlock(encryptedBlock, keyInt, subkeys, keyExt);
            if ((zeroes > 0) && i == encryptedMsg.length - 2) {
                System.arraycopy(HelperFunctions.longToBytes(decryptedBlock), 0, decryptedMsg, i * 8, 8 - zeroes);
                break;
            }
            System.arraycopy(HelperFunctions.longToBytes(decryptedBlock), 0, decryptedMsg, i * 8, 8);
        }
        return decryptedMsg;
    }
}
