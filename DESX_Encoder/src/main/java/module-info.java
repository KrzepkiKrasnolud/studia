module pl.crypto.zad1 {

    requires javafx.controls;
    requires javafx.fxml;


    opens pl.crypto.zad1 to javafx.fxml;
    exports pl.crypto.zad1;
}