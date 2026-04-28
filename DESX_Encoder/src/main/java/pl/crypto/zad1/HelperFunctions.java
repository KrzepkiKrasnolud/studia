//Hanna Dudek 251508, Jakub Smyczyński 251631
package pl.crypto.zad1;

public class HelperFunctions {

    public static long bytesToLong(byte[] data) {
        if (data.length != 8) {
            throw new IllegalArgumentException("Tablica musi mieć długość 8 bajtów");
        }
        long value = 0;
        for (int i = 0; i < 8; i++) {
            value = (value << 8) | (data[i] & 0xFF);
        }
        return value;
    }

    public static byte[] longToBytes(long value) {
        byte[] result = new byte[8];
        long temp = value;
        for (int i = 7; i >= 0; i--) {
            result[i] = (byte) (temp & 0xFF);
            temp >>>= 8;
        }
        return result;
    }

    public static long[] reverseSubkeys(long[] subkeys) {
        if (subkeys.length != 16) {
            throw new IllegalArgumentException("Powinno być 16 podkluczy");
        }
        long[] reversed = new long[16];
        for (int i = 0; i < 16; i++) {
            reversed[i] = subkeys[15 - i];
        }
        return reversed;
    }

    public static byte[][] bytesToBlocksWithPadding(byte[] msg) {
        int len = msg.length;
        int lenBlocks = (len + 7) / 8;
        int fullBlocks = len / 8;
        byte[][] result = new byte[lenBlocks + 1][8];
        for (int block = 0; block < fullBlocks; block++) {
            System.arraycopy(msg, block * 8, result[block], 0, 8);
        }
        int remaining = len % 8;
        if (remaining > 0) {
            System.arraycopy(msg, fullBlocks * 8, result[fullBlocks], 0, remaining);
            for (int i = remaining; i < 8; i++) {
                result[fullBlocks][i] = 0;
            }
        }
        result[lenBlocks] = longToBytes((remaining > 0) ? (8 - remaining) : 0);
        return result;
    }

    public static byte[] longArrayToBytes(long[] encryptedMsg) {
        byte[] result = new byte[encryptedMsg.length * 8];
        for (int i = 0; i < encryptedMsg.length; i++) {
            byte[] block = longToBytes(encryptedMsg[i]);
            System.arraycopy(block, 0, result, i * 8, 8);
        }
        return result;
    }

    public static long[] hexToLongArray(String hexString) {
        int blockSize = 16;
        int arrayLength = hexString.length() / blockSize;
        long[] result = new long[arrayLength];
        for (int i = 0; i < arrayLength; i++) {
            String hexValue = hexString.substring(i * blockSize, (i + 1) * blockSize);
            result[i] = Long.parseUnsignedLong(hexValue, 16);
        }
        return result;
    }
}
