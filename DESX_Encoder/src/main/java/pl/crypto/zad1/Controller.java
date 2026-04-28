//Hanna Dudek 251508, Jakub Smyczyński 251631
package pl.crypto.zad1;

import javafx.fxml.FXML;
import javafx.scene.control.*;
import javafx.stage.FileChooser;
import javafx.stage.Stage;

import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.util.Random;

public class Controller {

    @FXML
    private TextField key1, key2, key3, console;

    @FXML
    private TextArea plaintextWindow, cipherWindow;

    @FXML
    private RadioButton chooseWindow, chooseFile;

    @FXML
    private void initialize() {
        ToggleGroup windowOrFile = new ToggleGroup();
        chooseWindow.setToggleGroup(windowOrFile);
        chooseFile.setToggleGroup(windowOrFile);
        chooseWindow.setSelected(true);
        saveFileChooser.setTitle("Zapisz plik");
        saveFileChooser.getExtensionFilters().addAll(new FileChooser.ExtensionFilter("Wszystkie pliki", "*.*"));
        inputFileChooser.setTitle("Wybierz plik");
        console.setMouseTransparent(true);
    }

    private final Random random = new Random();
    private Stage stage;
    private final FileChooser inputFileChooser = new FileChooser();
    private final FileChooser saveFileChooser = new FileChooser();
    private File inputFile;
    private File saveFile;
    private String keyInt;
    private String keyDes;
    private String keyExt;
    private long[] subkeys = new long[16];
    private byte[] plaintextMsgBytes = null;
    private byte[] ciphertextMsgBytes = null;
    private long[] encryptedMsg = null;
    private byte[] decryptedMsg = null;

    public void setStage(Stage stage) {
        this.stage = stage;
    }

    private void print(String log) {
        System.out.println(log);
        console.setText(log);
    }

    @FXML
    private void keyGenButton() {
        TextField[] keyFields = { key1, key2, key3 };
        for (TextField keyField : keyFields) {
            StringBuilder builder = new StringBuilder();
            for (int i = 0; i < 8; i++) {
                builder.append((char) (random.nextInt(94) + 33));
            }
            keyField.setText(builder.toString());
        }
    }

    @FXML
    private void loadKeys() {
        File keyFile = inputFileChooser.showOpenDialog(stage);
        if (keyFile != null) {
            try (FileInputStream inputStream = new FileInputStream(keyFile)) {
                byte[] keyBytes = inputStream.readAllBytes();
                String[] keys = new String(keyBytes).split("\n");
                if (keys.length == 3) {
                    for (int i = 0; i < 3; i++) {
                        keys[i] = keys[i].trim();
                        if (keys[i].length() != 8) {
                            print("Każdy klucz musi mieć dokładnie 8 znaków");
                            return;
                        }
                        for (int j = 0; j < 8; j++) {
                            char c = keys[i].charAt(j);
                            if (c < 33 || c > 126) {
                                print("Każdy klucz powinien składać się z 8 standardowych znaków ASCII");
                                return;
                            }
                        }
                    }
                    key1.setText(keys[0]);
                    key2.setText(keys[1]);
                    key3.setText(keys[2]);
                    print("Załadowano klucze z pliku: " + keyFile.getAbsolutePath());
                } else {
                    print("Plik nie zawiera odpowiedniej liczby kluczy");
                }
            } catch (IOException e) {
                print("Błąd odczytu z pliku");
                throw new RuntimeException(e);
            }
        } else {
            print("Nie wybrano pliku");
        }
    }

    @FXML
    private void saveKeys() {
        File keyFile = saveFileChooser.showSaveDialog(stage);
        if (keyFile != null) {
            try (FileOutputStream outputStream = new FileOutputStream(keyFile)) {
                String keys = key1.getText() + "\n" + key2.getText() + "\n" + key3.getText();
                outputStream.write(keys.getBytes());
                print("Zapisano klucze do pliku: " + keyFile.getAbsolutePath());
            } catch (IOException e) {
                print("Błąd zapisu do pliku");
                throw new RuntimeException(e);
            }
        } else {
            print("Nie wybrano pliku");
        }
    }

    @FXML
    private void openPlaintextFile() {
        inputFile = inputFileChooser.showOpenDialog(stage);
        if (inputFile != null) {
            plaintextMsgBytes = new byte[(int) inputFile.length()];
            try (FileInputStream inputStream = new FileInputStream(inputFile)) {
                inputStream.read(plaintextMsgBytes);
            } catch (IOException e) {
                print("Błąd odczytu pliku");
                throw new RuntimeException(e);
            }
            print("Wybrany plik: " + inputFile.getAbsolutePath());
        }
        else {
            print("Nie wybrano pliku");
        }
    }

    @FXML
    private void openCiphertextFile() {
        inputFile = inputFileChooser.showOpenDialog(stage);
        if (inputFile != null) {
            ciphertextMsgBytes = new byte[(int) inputFile.length()];
            try (FileInputStream inputStream = new FileInputStream(inputFile)) {
                inputStream.read(ciphertextMsgBytes);
            } catch (IOException e) {
                print("Błąd odczytu pliku");
                throw new RuntimeException(e);
            }
            print("Wybrany plik: " + inputFile.getAbsolutePath());
        }
        else {
            print("Nie wybrano pliku");
        }
    }

    @FXML
    private void savePlaintextFile() {
        if (decryptedMsg == null || decryptedMsg.length == 0) {
            print("Brak zaszyfrowanych danych do zapisania");
            return;
        }
        saveFile = saveFileChooser.showSaveDialog(stage);
        if (saveFile != null) {
            try (FileOutputStream outputStream = new FileOutputStream(saveFile)) {
                outputStream.write(decryptedMsg);
            } catch (IOException e) {
                print("Błąd zapisu do pliku");
                throw new RuntimeException(e);
            }
            print("Utworzony plik: " + saveFile.getAbsolutePath());
        }
        else {
            print("Nie wybrano pliku");
        }
    }

    @FXML
    private void saveCiphertextFile() {
        if (encryptedMsg == null || encryptedMsg.length == 0) {
            print("Brak zaszyfrowanych danych do zapisania");
            return;
        }
        saveFile = saveFileChooser.showSaveDialog(stage);
        if (saveFile != null) {
            try (FileOutputStream outputStream = new FileOutputStream(saveFile)) {
                for (long l : encryptedMsg) {
                    outputStream.write(HelperFunctions.longToBytes(l));
                }
            } catch (IOException e) {
                print("Błąd zapisu do pliku");
                throw new RuntimeException(e);
            }
            print("Utworzony plik: " + saveFile.getAbsolutePath());
        }
        else {
            print("Nie wybrano pliku");
        }
    }

    private boolean enOrDeCodeInit() {
        String[] keys = { key1.getText(), key2.getText(), key3.getText() };
        for (String key : keys) {
            for (int i = 0; i < key.length(); i++) {
                char c = key.charAt(i);
                if (key.length() != 8 || c < 33 || c > 126) {
                    print("Każdy klucz powinien składać się z 8 standardowych znaków ASCII");
                    return false;
                }
            }
        }
        keyInt = keys[0];
        keyDes = keys[1];
        keyExt = keys[2];
        subkeys = Des.generateSubkeys(keyDes);
        return true;
    }

    @FXML
    private void encodeButton() {
        if (!enOrDeCodeInit()) return;
        if (chooseWindow.isSelected()) {
            if (plaintextWindow.getText().isEmpty()) {
                print("Wpisz coś do zaszyfrowania");
                return;
            }
            byte[] msg = plaintextWindow.getText().getBytes();
            byte[][] msgBlocks = HelperFunctions.bytesToBlocksWithPadding(msg);
            long[] encryptedMsg = Desx.encryptor(msgBlocks, keyInt, subkeys, keyExt);
            StringBuilder encryptedMsgHex = new StringBuilder();
            for (long l : encryptedMsg) {
                encryptedMsgHex.append(String.format("%016X", l));
            }
            cipherWindow.setText(encryptedMsgHex.toString());
            print("Zaszyfrowano tekst");
            return;
        }
        if (plaintextMsgBytes == null) {
            print("Wybierz plik do zaszyfrowania");
            return;
        }
        byte[][] msgBlocks = HelperFunctions.bytesToBlocksWithPadding(plaintextMsgBytes);
        encryptedMsg = Desx.encryptor(msgBlocks, keyInt, subkeys, keyExt);
        print("Zaszyfrowano plik");
    }

    @FXML
    private void decodeButton() {
        if (!enOrDeCodeInit()) return;
        if (chooseWindow.isSelected()) {
            if (cipherWindow.getText().isEmpty()) {
                print("Wpisz coś do odszyfrowania");
                return;
            }
            String msg = cipherWindow.getText();
            long[] msgBlocks = HelperFunctions.hexToLongArray(msg);
            String decryptedMsg = new String(Desx.decryptor(msgBlocks, keyInt, subkeys, keyExt));
            plaintextWindow.setText(decryptedMsg);
            print("Odszyfrowano tekst");
            return;
        }
        if (ciphertextMsgBytes == null) {
            print("Najpierw wybierz plik, który chcesz odszyfrować");
            return;
        }
        long[] encryptedMsgLocal = new long[ciphertextMsgBytes.length / 8];
        for (int i = 0; i < encryptedMsgLocal.length; i++) {
            byte[] block = new byte[8];
            System.arraycopy(ciphertextMsgBytes, i * 8, block, 0, 8);
            encryptedMsgLocal[i] = HelperFunctions.bytesToLong(block);
        }
        decryptedMsg = Desx.decryptor(encryptedMsgLocal, keyInt, subkeys, keyExt);
        print("Odszyfrowano plik");
    }
}